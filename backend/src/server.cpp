#define _WIN32_WINNT 0x0601
#include "../include/auth.hpp"
#include "../include/db.hpp"
#include "../include/json.hpp"
#include "../include/qr_analyzer.hpp"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using socket_t = SOCKET;
#define CLOSE_SOCKET closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define CLOSE_SOCKET close
#endif

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace paysafe;

struct HttpRequest {
    std::string method;
    std::string path;
    std::string query;
    std::map<std::string, std::string> headers;
    std::string body;
};

struct HttpResponse {
    int status = 200;
    std::string status_text = "OK";
    std::string content_type = "application/json; charset=utf-8";
    std::string body;
};

static std::string get_query_param(const std::string& query, const std::string& key) {
    std::istringstream ss(query);
    std::string item;
    while (std::getline(ss, item, '&')) {
        size_t eq = item.find('=');
        if (eq != std::string::npos && item.substr(0, eq) == key) {
            return url_decode(item.substr(eq + 1));
        }
    }
    return "";
}

static std::string extract_bearer_token(const HttpRequest& req) {
    auto it = req.headers.find("authorization");
    if (it == req.headers.end()) return "";
    const std::string& val = it->second;
    if (val.size() > 7 && to_lower(val.substr(0, 7)) == "bearer ") {
        return val.substr(7);
    }
    return "";
}

static int authenticate_user(Database& db, const HttpRequest& req) {
    std::string token = extract_bearer_token(req);
    if (token.empty()) return -1;
    std::lock_guard<std::mutex> lock(db.mutex());
    sqlite3_stmt* stmt = nullptr;
    int uid = -1;
    const char* sql = "SELECT user_id FROM sessions WHERE token = ?;";
    if (sqlite3_prepare_v2(db.handle(), sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, token.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_ROW) uid = sqlite3_column_int(stmt, 0);
        sqlite3_finalize(stmt);
    }
    return uid;
}

static HttpResponse json_error(int status, const std::string& status_text, const std::string& msg) {
    return {status, status_text, "application/json; charset=utf-8", "{\"error\":" + json_str(msg) + "}"};
}

static HttpResponse handle_request(Database& db, const HttpRequest& req) {
    if (req.method == "OPTIONS") {
        return {204, "No Content", "text/plain", ""};
    }

    if (req.method == "GET" && req.path == "/api/health") {
        return {200, "OK", "application/json; charset=utf-8",
                "{\"status\":\"ok\",\"service\":\"PaySafe C++ REST API\",\"version\":\"1.0.0\"}"};
    }

    // POST /api/auth/register
    if (req.method == "POST" && req.path == "/api/auth/register") {
        auto body = JsonParser::parse_object(req.body);
        std::string name = body["name"];
        std::string email = to_lower(body["email"]);
        std::string phone = body["phone"];
        std::string password = body["password"];
        std::string lang = body.count("language") && !body["language"].empty() ? body["language"] : "en";

        if (name.empty() || email.empty() || password.size() < 6) {
            return json_error(400, "Bad Request", "Name, valid email, and password (min 6 chars) are required.");
        }

        std::string salt = random_hex(16);
        std::string hash = hash_password(password, salt);
        std::string token = random_hex(24);
        int user_id = -1;

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            sqlite3_stmt* stmt = nullptr;
            const char* sql = "INSERT INTO users (name, email, phone, password_hash, salt, language) VALUES (?, ?, ?, ?, ?, ?);";
            if (sqlite3_prepare_v2(db.handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
                return json_error(500, "Internal Server Error", "Database error");
            }
            sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 2, email.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 3, phone.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 4, hash.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 5, salt.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 6, lang.c_str(), -1, SQLITE_TRANSIENT);
            int rc = sqlite3_step(stmt);
            sqlite3_finalize(stmt);
            if (rc != SQLITE_DONE) {
                return json_error(409, "Conflict", "Email already registered.");
            }
            user_id = static_cast<int>(sqlite3_last_insert_rowid(db.handle()));

            sqlite3_stmt* s2 = nullptr;
            if (sqlite3_prepare_v2(db.handle(), "INSERT INTO sessions (token, user_id) VALUES (?, ?);", -1, &s2, nullptr) == SQLITE_OK) {
                sqlite3_bind_text(s2, 1, token.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int(s2, 2, user_id);
                sqlite3_step(s2);
                sqlite3_finalize(s2);
            }

            sqlite3_stmt* s3 = nullptr;
            if (sqlite3_prepare_v2(db.handle(),
                "INSERT INTO notifications (user_id, title_en, title_ta, body_en, body_ta) VALUES (?, 'Welcome to PaySafe', 'PaySafe-க்கு வரவேற்கிறோம்', 'Your account is active. Explore UPI safety tips and QR scanner.', 'உங்கள் கணக்கு செயலில் உள்ளது. UPI பாதுகாப்பு குறிப்புகளைப் பாருங்கள்.');",
                -1, &s3, nullptr) == SQLITE_OK) {
                sqlite3_bind_int(s3, 1, user_id);
                sqlite3_step(s3);
                sqlite3_finalize(s3);
            }
        }

        std::ostringstream oss;
        oss << "{\"token\":" << json_str(token)
            << ",\"user\":{\"id\":" << user_id
            << ",\"name\":" << json_str(name)
            << ",\"email\":" << json_str(email)
            << ",\"phone\":" << json_str(phone)
            << ",\"language\":" << json_str(lang) << "}}";
        return {201, "Created", "application/json; charset=utf-8", oss.str()};
    }

    // POST /api/auth/login
    if (req.method == "POST" && req.path == "/api/auth/login") {
        auto body = JsonParser::parse_object(req.body);
        std::string email = to_lower(body["email"]);
        std::string password = body["password"];
        if (email.empty() || password.empty()) {
            return json_error(400, "Bad Request", "Email and password are required.");
        }

        int uid = -1;
        std::string name, phone, stored_hash, salt, lang;
        {
            std::lock_guard<std::mutex> lock(db.mutex());
            sqlite3_stmt* stmt = nullptr;
            const char* sql = "SELECT id, name, phone, password_hash, salt, language FROM users WHERE email = ?;";
            if (sqlite3_prepare_v2(db.handle(), sql, -1, &stmt, nullptr) == SQLITE_OK) {
                sqlite3_bind_text(stmt, 1, email.c_str(), -1, SQLITE_TRANSIENT);
                if (sqlite3_step(stmt) == SQLITE_ROW) {
                    uid = sqlite3_column_int(stmt, 0);
                    name = Database::col_str(stmt, 1);
                    phone = Database::col_str(stmt, 2);
                    stored_hash = Database::col_str(stmt, 3);
                    salt = Database::col_str(stmt, 4);
                    lang = Database::col_str(stmt, 5);
                }
                sqlite3_finalize(stmt);
            }
        }

        if (uid < 0 || hash_password(password, salt) != stored_hash) {
            return json_error(401, "Unauthorized", "Invalid email or password.");
        }

        std::string token = random_hex(24);
        {
            std::lock_guard<std::mutex> lock(db.mutex());
            sqlite3_stmt* stmt = nullptr;
            if (sqlite3_prepare_v2(db.handle(), "INSERT INTO sessions (token, user_id) VALUES (?, ?);", -1, &stmt, nullptr) == SQLITE_OK) {
                sqlite3_bind_text(stmt, 1, token.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int(stmt, 2, uid);
                sqlite3_step(stmt);
                sqlite3_finalize(stmt);
            }
        }

        std::ostringstream oss;
        oss << "{\"token\":" << json_str(token)
            << ",\"user\":{\"id\":" << uid
            << ",\"name\":" << json_str(name)
            << ",\"email\":" << json_str(email)
            << ",\"phone\":" << json_str(phone)
            << ",\"language\":" << json_str(lang) << "}}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // POST /api/auth/logout
    if (req.method == "POST" && req.path == "/api/auth/logout") {
        std::string token = extract_bearer_token(req);
        if (!token.empty()) {
            std::lock_guard<std::mutex> lock(db.mutex());
            sqlite3_stmt* stmt = nullptr;
            if (sqlite3_prepare_v2(db.handle(), "DELETE FROM sessions WHERE token = ?;", -1, &stmt, nullptr) == SQLITE_OK) {
                sqlite3_bind_text(stmt, 1, token.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_step(stmt);
                sqlite3_finalize(stmt);
            }
        }
        return {200, "OK", "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    // GET /api/profile
    if (req.method == "GET" && req.path == "/api/profile") {
        int uid = authenticate_user(db, req);
        if (uid < 0) return json_error(401, "Unauthorized", "Valid Bearer token required.");
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        std::ostringstream oss;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id, name, email, phone, language, created_at FROM users WHERE id = ?;", -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, uid);
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                oss << "{\"id\":" << sqlite3_column_int(stmt, 0)
                    << ",\"name\":" << json_str(Database::col_str(stmt, 1))
                    << ",\"email\":" << json_str(Database::col_str(stmt, 2))
                    << ",\"phone\":" << json_str(Database::col_str(stmt, 3))
                    << ",\"language\":" << json_str(Database::col_str(stmt, 4))
                    << ",\"created_at\":" << json_str(Database::col_str(stmt, 5)) << "}";
            }
            sqlite3_finalize(stmt);
        }
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // PUT /api/profile
    if (req.method == "PUT" && req.path == "/api/profile") {
        int uid = authenticate_user(db, req);
        if (uid < 0) return json_error(401, "Unauthorized", "Valid Bearer token required.");
        auto body = JsonParser::parse_object(req.body);
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        const char* sql = "UPDATE users SET name = COALESCE(NULLIF(?, ''), name), phone = COALESCE(NULLIF(?, ''), phone), language = COALESCE(NULLIF(?, ''), language) WHERE id = ?;";
        if (sqlite3_prepare_v2(db.handle(), sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, body["name"].c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 2, body["phone"].c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 3, body["language"].c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(stmt, 4, uid);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
        return {200, "OK", "application/json; charset=utf-8", "{\"updated\":true}"};
    }

    // GET /api/dashboard
    if (req.method == "GET" && req.path == "/api/dashboard") {
        int uid = authenticate_user(db, req);
        int tips_count = 0, fraud_count = 0, scans_count = 0, unread_notif = 0, best_quiz = 0;
        {
            std::lock_guard<std::mutex> lock(db.mutex());
            auto scalar = [&](const char* sql, int bind_uid) -> int {
                sqlite3_stmt* st = nullptr;
                int v = 0;
                if (sqlite3_prepare_v2(db.handle(), sql, -1, &st, nullptr) == SQLITE_OK) {
                    if (bind_uid > 0) sqlite3_bind_int(st, 1, bind_uid);
                    if (sqlite3_step(st) == SQLITE_ROW) v = sqlite3_column_int(st, 0);
                    sqlite3_finalize(st);
                }
                return v;
            };
            tips_count = scalar("SELECT COUNT(*) FROM safety_tips;", 0);
            fraud_count = scalar("SELECT COUNT(*) FROM fraud_guides;", 0);
            if (uid > 0) {
                scans_count = scalar("SELECT COUNT(*) FROM qr_scans WHERE user_id = ?;", uid);
                unread_notif = scalar("SELECT COUNT(*) FROM notifications WHERE user_id = ? AND is_read = 0;", uid);
                best_quiz = scalar("SELECT COALESCE(MAX(percentage), 0) FROM quiz_results WHERE user_id = ?;", uid);
            }
        }
        std::ostringstream oss;
        oss << "{\"tips_count\":" << tips_count
            << ",\"fraud_guides_count\":" << fraud_count
            << ",\"scans_count\":" << scans_count
            << ",\"unread_notifications\":" << unread_notif
            << ",\"best_quiz_score\":" << best_quiz
            << ",\"helpline\":\"1930\",\"portal\":\"https://cybercrime.gov.in\"}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // GET /api/tips
    if (req.method == "GET" && req.path == "/api/tips") {
        std::string q = to_lower(get_query_param(req.query, "q"));
        std::string cat = get_query_param(req.query, "category");
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        std::ostringstream oss;
        oss << "{\"tips\":[";
        bool first = true;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id, category, title_en, title_ta, summary_en, summary_ta, content_en, content_ta, severity, is_featured FROM safety_tips ORDER BY is_featured DESC, id ASC;", -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                std::string category = Database::col_str(stmt, 1);
                std::string t_en = Database::col_str(stmt, 2);
                std::string s_en = Database::col_str(stmt, 4);
                if (!cat.empty() && category != cat) continue;
                if (!q.empty() && to_lower(t_en + " " + s_en + " " + category).find(q) == std::string::npos) continue;
                if (!first) oss << ",";
                first = false;
                oss << "{\"id\":" << sqlite3_column_int(stmt, 0)
                    << ",\"category\":" << json_str(category)
                    << ",\"title_en\":" << json_str(t_en)
                    << ",\"title_ta\":" << json_str(Database::col_str(stmt, 3))
                    << ",\"summary_en\":" << json_str(s_en)
                    << ",\"summary_ta\":" << json_str(Database::col_str(stmt, 5))
                    << ",\"content_en\":" << json_str(Database::col_str(stmt, 6))
                    << ",\"content_ta\":" << json_str(Database::col_str(stmt, 7))
                    << ",\"severity\":" << json_str(Database::col_str(stmt, 8))
                    << ",\"is_featured\":" << (sqlite3_column_int(stmt, 9) ? "true" : "false") << "}";
            }
            sqlite3_finalize(stmt);
        }
        oss << "]}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // GET /api/fraud-guides
    if (req.method == "GET" && req.path == "/api/fraud-guides") {
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        std::ostringstream oss;
        oss << "{\"guides\":[";
        bool first = true;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id, fraud_type, title_en, title_ta, red_flags_en, red_flags_ta, prevention_en, prevention_ta, severity FROM fraud_guides ORDER BY id ASC;", -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                if (!first) oss << ",";
                first = false;
                oss << "{\"id\":" << sqlite3_column_int(stmt, 0)
                    << ",\"fraud_type\":" << json_str(Database::col_str(stmt, 1))
                    << ",\"title_en\":" << json_str(Database::col_str(stmt, 2))
                    << ",\"title_ta\":" << json_str(Database::col_str(stmt, 3))
                    << ",\"red_flags_en\":" << json_str(Database::col_str(stmt, 4))
                    << ",\"red_flags_ta\":" << json_str(Database::col_str(stmt, 5))
                    << ",\"prevention_en\":" << json_str(Database::col_str(stmt, 6))
                    << ",\"prevention_ta\":" << json_str(Database::col_str(stmt, 7))
                    << ",\"severity\":" << json_str(Database::col_str(stmt, 8)) << "}";
            }
            sqlite3_finalize(stmt);
        }
        oss << "]}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // GET /api/quiz/questions
    if (req.method == "GET" && req.path == "/api/quiz/questions") {
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        std::ostringstream oss;
        oss << "{\"questions\":[";
        bool first = true;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id, question_en, question_ta, options_en, options_ta, correct_index, explanation_en, explanation_ta FROM quiz_questions ORDER BY id ASC;", -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                if (!first) oss << ",";
                first = false;
                oss << "{\"id\":" << sqlite3_column_int(stmt, 0)
                    << ",\"question_en\":" << json_str(Database::col_str(stmt, 1))
                    << ",\"question_ta\":" << json_str(Database::col_str(stmt, 2))
                    << ",\"options_en\":" << Database::col_str(stmt, 3)
                    << ",\"options_ta\":" << Database::col_str(stmt, 4)
                    << ",\"correct_index\":" << sqlite3_column_int(stmt, 5)
                    << ",\"explanation_en\":" << json_str(Database::col_str(stmt, 6))
                    << ",\"explanation_ta\":" << json_str(Database::col_str(stmt, 7)) << "}";
            }
            sqlite3_finalize(stmt);
        }
        oss << "]}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // POST /api/quiz/submit
    if (req.method == "POST" && req.path == "/api/quiz/submit") {
        int uid = authenticate_user(db, req);
        if (uid < 0) return json_error(401, "Unauthorized", "Valid Bearer token required.");
        auto body = JsonParser::parse_object(req.body);
        auto answers = JsonParser::parse_int_array(body["answers"]);

        std::vector<int> correct;
        {
            std::lock_guard<std::mutex> lock(db.mutex());
            sqlite3_stmt* stmt = nullptr;
            if (sqlite3_prepare_v2(db.handle(), "SELECT correct_index FROM quiz_questions ORDER BY id ASC;", -1, &stmt, nullptr) == SQLITE_OK) {
                while (sqlite3_step(stmt) == SQLITE_ROW) correct.push_back(sqlite3_column_int(stmt, 0));
                sqlite3_finalize(stmt);
            }
        }
        int total = static_cast<int>(correct.size());
        int score = 0;
        for (size_t i = 0; i < correct.size() && i < answers.size(); ++i) {
            if (answers[i] == correct[i]) ++score;
        }
        int pct = total > 0 ? (score * 100 / total) : 0;

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            sqlite3_stmt* stmt = nullptr;
            if (sqlite3_prepare_v2(db.handle(), "INSERT INTO quiz_results (user_id, score, total, percentage) VALUES (?, ?, ?, ?);", -1, &stmt, nullptr) == SQLITE_OK) {
                sqlite3_bind_int(stmt, 1, uid);
                sqlite3_bind_int(stmt, 2, score);
                sqlite3_bind_int(stmt, 3, total);
                sqlite3_bind_int(stmt, 4, pct);
                sqlite3_step(stmt);
                sqlite3_finalize(stmt);
            }
        }
        std::ostringstream oss;
        oss << "{\"score\":" << score << ",\"total\":" << total << ",\"percentage\":" << pct << "}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // GET /api/quiz/history
    if (req.method == "GET" && req.path == "/api/quiz/history") {
        int uid = authenticate_user(db, req);
        if (uid < 0) return json_error(401, "Unauthorized", "Valid Bearer token required.");
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        std::ostringstream oss;
        oss << "{\"history\":[";
        bool first = true;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id, score, total, percentage, taken_at FROM quiz_results WHERE user_id = ? ORDER BY id DESC LIMIT 20;", -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, uid);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                if (!first) oss << ",";
                first = false;
                oss << "{\"id\":" << sqlite3_column_int(stmt, 0)
                    << ",\"score\":" << sqlite3_column_int(stmt, 1)
                    << ",\"total\":" << sqlite3_column_int(stmt, 2)
                    << ",\"percentage\":" << sqlite3_column_int(stmt, 3)
                    << ",\"taken_at\":" << json_str(Database::col_str(stmt, 4)) << "}";
            }
            sqlite3_finalize(stmt);
        }
        oss << "]}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // GET /api/rights
    if (req.method == "GET" && req.path == "/api/rights") {
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        std::ostringstream oss;
        oss << "{\"rights\":[";
        bool first = true;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id, section, title_en, title_ta, description_en, description_ta FROM user_rights ORDER BY id ASC;", -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                if (!first) oss << ",";
                first = false;
                oss << "{\"id\":" << sqlite3_column_int(stmt, 0)
                    << ",\"section\":" << json_str(Database::col_str(stmt, 1))
                    << ",\"title_en\":" << json_str(Database::col_str(stmt, 2))
                    << ",\"title_ta\":" << json_str(Database::col_str(stmt, 3))
                    << ",\"description_en\":" << json_str(Database::col_str(stmt, 4))
                    << ",\"description_ta\":" << json_str(Database::col_str(stmt, 5)) << "}";
            }
            sqlite3_finalize(stmt);
        }
        oss << "]}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // GET /api/faqs
    if (req.method == "GET" && req.path == "/api/faqs") {
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        std::ostringstream oss;
        oss << "{\"faqs\":[";
        bool first = true;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id, category, question_en, question_ta, answer_en, answer_ta FROM faqs ORDER BY id ASC;", -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                if (!first) oss << ",";
                first = false;
                oss << "{\"id\":" << sqlite3_column_int(stmt, 0)
                    << ",\"category\":" << json_str(Database::col_str(stmt, 1))
                    << ",\"question_en\":" << json_str(Database::col_str(stmt, 2))
                    << ",\"question_ta\":" << json_str(Database::col_str(stmt, 3))
                    << ",\"answer_en\":" << json_str(Database::col_str(stmt, 4))
                    << ",\"answer_ta\":" << json_str(Database::col_str(stmt, 5)) << "}";
            }
            sqlite3_finalize(stmt);
        }
        oss << "]}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // POST /api/qr/analyze
    if (req.method == "POST" && req.path == "/api/qr/analyze") {
        int uid = authenticate_user(db, req);
        auto body = JsonParser::parse_object(req.body);
        std::string payload = body["payload"];
        if (payload.empty()) return json_error(400, "Bad Request", "QR payload is required.");

        QrAnalysisResult res = analyze_qr_payload(payload);
        std::ostringstream reasons_json;
        reasons_json << "[";
        for (size_t i = 0; i < res.reasons.size(); ++i) {
            if (i > 0) reasons_json << ",";
            reasons_json << json_str(res.reasons[i]);
        }
        reasons_json << "]";

        int scan_id = 0;
        if (uid > 0) {
            std::lock_guard<std::mutex> lock(db.mutex());
            sqlite3_stmt* stmt = nullptr;
            const char* sql = "INSERT INTO qr_scans (user_id, raw_payload, upi_id, payee_name, amount, risk_level, risk_reasons) VALUES (?, ?, ?, ?, ?, ?, ?);";
            if (sqlite3_prepare_v2(db.handle(), sql, -1, &stmt, nullptr) == SQLITE_OK) {
                sqlite3_bind_int(stmt, 1, uid);
                sqlite3_bind_text(stmt, 2, payload.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 3, res.upi_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 4, res.payee_name.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 5, res.amount.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 6, res.risk_level.c_str(), -1, SQLITE_TRANSIENT);
                std::string rstr = reasons_json.str();
                sqlite3_bind_text(stmt, 7, rstr.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_step(stmt);
                sqlite3_finalize(stmt);
                scan_id = static_cast<int>(sqlite3_last_insert_rowid(db.handle()));
            }
        }

        std::ostringstream oss;
        oss << "{\"id\":" << scan_id
            << ",\"is_upi\":" << (res.is_upi ? "true" : "false")
            << ",\"upi_id\":" << json_str(res.upi_id)
            << ",\"payee_name\":" << json_str(res.payee_name)
            << ",\"amount\":" << json_str(res.amount)
            << ",\"currency\":" << json_str(res.currency)
            << ",\"risk_level\":" << json_str(res.risk_level)
            << ",\"reasons\":" << reasons_json.str() << "}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // GET /api/qr/history
    if (req.method == "GET" && req.path == "/api/qr/history") {
        int uid = authenticate_user(db, req);
        if (uid < 0) return json_error(401, "Unauthorized", "Valid Bearer token required.");
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        std::ostringstream oss;
        oss << "{\"history\":[";
        bool first = true;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id, raw_payload, upi_id, payee_name, amount, risk_level, risk_reasons, scanned_at FROM qr_scans WHERE user_id = ? ORDER BY id DESC LIMIT 50;", -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, uid);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                if (!first) oss << ",";
                first = false;
                oss << "{\"id\":" << sqlite3_column_int(stmt, 0)
                    << ",\"raw_payload\":" << json_str(Database::col_str(stmt, 1))
                    << ",\"upi_id\":" << json_str(Database::col_str(stmt, 2))
                    << ",\"payee_name\":" << json_str(Database::col_str(stmt, 3))
                    << ",\"amount\":" << json_str(Database::col_str(stmt, 4))
                    << ",\"risk_level\":" << json_str(Database::col_str(stmt, 5))
                    << ",\"reasons\":" << Database::col_str(stmt, 6)
                    << ",\"scanned_at\":" << json_str(Database::col_str(stmt, 7)) << "}";
            }
            sqlite3_finalize(stmt);
        }
        oss << "]}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // GET /api/bookmarks
    if (req.method == "GET" && req.path == "/api/bookmarks") {
        int uid = authenticate_user(db, req);
        if (uid < 0) return json_error(401, "Unauthorized", "Valid Bearer token required.");
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        std::ostringstream oss;
        oss << "{\"bookmarks\":[";
        bool first = true;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id, item_type, item_id, created_at FROM bookmarks WHERE user_id = ? ORDER BY id DESC;", -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, uid);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                if (!first) oss << ",";
                first = false;
                oss << "{\"id\":" << sqlite3_column_int(stmt, 0)
                    << ",\"item_type\":" << json_str(Database::col_str(stmt, 1))
                    << ",\"item_id\":" << sqlite3_column_int(stmt, 2)
                    << ",\"created_at\":" << json_str(Database::col_str(stmt, 3)) << "}";
            }
            sqlite3_finalize(stmt);
        }
        oss << "]}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // POST /api/bookmarks/toggle
    if (req.method == "POST" && req.path == "/api/bookmarks/toggle") {
        int uid = authenticate_user(db, req);
        if (uid < 0) return json_error(401, "Unauthorized", "Valid Bearer token required.");
        auto body = JsonParser::parse_object(req.body);
        std::string item_type = body.count("item_type") && !body["item_type"].empty() ? body["item_type"] : "tip";
        int item_id = 0;
        try { item_id = std::stoi(body["item_id"]); } catch (...) {}
        if (item_id <= 0) return json_error(400, "Bad Request", "Valid item_id required.");

        bool bookmarked = false;
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* chk = nullptr;
        bool exists = false;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id FROM bookmarks WHERE user_id = ? AND item_type = ? AND item_id = ?;", -1, &chk, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(chk, 1, uid);
            sqlite3_bind_text(chk, 2, item_type.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_int(chk, 3, item_id);
            exists = (sqlite3_step(chk) == SQLITE_ROW);
            sqlite3_finalize(chk);
        }
        if (exists) {
            sqlite3_stmt* del = nullptr;
            if (sqlite3_prepare_v2(db.handle(), "DELETE FROM bookmarks WHERE user_id = ? AND item_type = ? AND item_id = ?;", -1, &del, nullptr) == SQLITE_OK) {
                sqlite3_bind_int(del, 1, uid);
                sqlite3_bind_text(del, 2, item_type.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int(del, 3, item_id);
                sqlite3_step(del);
                sqlite3_finalize(del);
            }
            bookmarked = false;
        } else {
            sqlite3_stmt* ins = nullptr;
            if (sqlite3_prepare_v2(db.handle(), "INSERT INTO bookmarks (user_id, item_type, item_id) VALUES (?, ?, ?);", -1, &ins, nullptr) == SQLITE_OK) {
                sqlite3_bind_int(ins, 1, uid);
                sqlite3_bind_text(ins, 2, item_type.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_int(ins, 3, item_id);
                sqlite3_step(ins);
                sqlite3_finalize(ins);
            }
            bookmarked = true;
        }
        return {200, "OK", "application/json; charset=utf-8",
                std::string("{\"bookmarked\":") + (bookmarked ? "true" : "false") + "}"};
    }

    // GET /api/notifications
    if (req.method == "GET" && req.path == "/api/notifications") {
        int uid = authenticate_user(db, req);
        if (uid < 0) return json_error(401, "Unauthorized", "Valid Bearer token required.");
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        std::ostringstream oss;
        oss << "{\"notifications\":[";
        bool first = true;
        if (sqlite3_prepare_v2(db.handle(), "SELECT id, title_en, title_ta, body_en, body_ta, is_read, created_at FROM notifications WHERE user_id = ? ORDER BY id DESC;", -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, uid);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                if (!first) oss << ",";
                first = false;
                oss << "{\"id\":" << sqlite3_column_int(stmt, 0)
                    << ",\"title_en\":" << json_str(Database::col_str(stmt, 1))
                    << ",\"title_ta\":" << json_str(Database::col_str(stmt, 2))
                    << ",\"body_en\":" << json_str(Database::col_str(stmt, 3))
                    << ",\"body_ta\":" << json_str(Database::col_str(stmt, 4))
                    << ",\"is_read\":" << (sqlite3_column_int(stmt, 5) ? "true" : "false")
                    << ",\"created_at\":" << json_str(Database::col_str(stmt, 6)) << "}";
            }
            sqlite3_finalize(stmt);
        }
        oss << "]}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    // POST /api/notifications/read
    if (req.method == "POST" && req.path == "/api/notifications/read") {
        int uid = authenticate_user(db, req);
        if (uid < 0) return json_error(401, "Unauthorized", "Valid Bearer token required.");
        auto body = JsonParser::parse_object(req.body);
        int nid = 0;
        try { nid = std::stoi(body["id"]); } catch (...) {}
        std::lock_guard<std::mutex> lock(db.mutex());
        sqlite3_stmt* stmt = nullptr;
        const char* sql = nid > 0
            ? "UPDATE notifications SET is_read = 1 WHERE user_id = ? AND id = ?;"
            : "UPDATE notifications SET is_read = 1 WHERE user_id = ?;";
        if (sqlite3_prepare_v2(db.handle(), sql, -1, &stmt, nullptr) == SQLITE_OK) {
            sqlite3_bind_int(stmt, 1, uid);
            if (nid > 0) sqlite3_bind_int(stmt, 2, nid);
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
        return {200, "OK", "application/json; charset=utf-8", "{\"ok\":true}"};
    }

    // GET /api/search?q=...
    if (req.method == "GET" && req.path == "/api/search") {
        std::string q = to_lower(get_query_param(req.query, "q"));
        std::ostringstream oss;
        oss << "{\"results\":[";
        bool first = true;
        std::lock_guard<std::mutex> lock(db.mutex());
        auto search_table = [&](const char* type, const char* sql) {
            sqlite3_stmt* stmt = nullptr;
            if (sqlite3_prepare_v2(db.handle(), sql, -1, &stmt, nullptr) == SQLITE_OK) {
                while (sqlite3_step(stmt) == SQLITE_ROW) {
                    int id = sqlite3_column_int(stmt, 0);
                    std::string t_en = Database::col_str(stmt, 1);
                    std::string d_en = Database::col_str(stmt, 2);
                    if (q.empty() || to_lower(t_en + " " + d_en).find(q) != std::string::npos) {
                        if (!first) oss << ",";
                        first = false;
                        oss << "{\"type\":" << json_str(type)
                            << ",\"id\":" << id
                            << ",\"title_en\":" << json_str(t_en)
                            << ",\"summary_en\":" << json_str(d_en) << "}";
                    }
                }
                sqlite3_finalize(stmt);
            }
        };
        search_table("tip", "SELECT id, title_en, summary_en FROM safety_tips;");
        search_table("fraud", "SELECT id, title_en, red_flags_en FROM fraud_guides;");
        search_table("faq", "SELECT id, question_en, answer_en FROM faqs;");
        search_table("right", "SELECT id, title_en, description_en FROM user_rights;");
        oss << "]}";
        return {200, "OK", "application/json; charset=utf-8", oss.str()};
    }

    return json_error(404, "Not Found", "Endpoint not found: " + req.path);
}

static void handle_client(socket_t client, Database* db) {
    std::string raw;
    char buf[4096];
    int content_length = 0;
    size_t header_end = std::string::npos;

    while (true) {
        int n = recv(client, buf, sizeof(buf), 0);
        if (n <= 0) break;
        raw.append(buf, n);
        if (header_end == std::string::npos) {
            header_end = raw.find("\r\n\r\n");
            if (header_end != std::string::npos) {
                std::string hdrs = to_lower(raw.substr(0, header_end));
                size_t cl = hdrs.find("content-length:");
                if (cl != std::string::npos) {
                    size_t eol = hdrs.find("\r\n", cl);
                    try { content_length = std::stoi(hdrs.substr(cl + 15, eol - (cl + 15))); } catch (...) {}
                }
            }
        }
        if (header_end != std::string::npos && raw.size() >= header_end + 4 + content_length) break;
    }

    if (header_end != std::string::npos) {
        HttpRequest req;
        std::istringstream iss(raw.substr(0, header_end));
        std::string line, target, version;
        std::getline(iss, line);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream rl(line);
        rl >> req.method >> target >> version;

        size_t qpos = target.find('?');
        if (qpos != std::string::npos) {
            req.path = target.substr(0, qpos);
            req.query = target.substr(qpos + 1);
        } else {
            req.path = target;
        }

        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t colon = line.find(':');
            if (colon != std::string::npos) {
                std::string k = to_lower(line.substr(0, colon));
                std::string v = line.substr(colon + 1);
                size_t s = v.find_first_not_of(" \t");
                req.headers[k] = (s == std::string::npos) ? "" : v.substr(s);
            }
        }
        req.body = raw.substr(header_end + 4, content_length);

        HttpResponse res = handle_request(*db, req);
        std::ostringstream out;
        out << "HTTP/1.1 " << res.status << " " << res.status_text << "\r\n"
            << "Content-Type: " << res.content_type << "\r\n"
            << "Access-Control-Allow-Origin: *\r\n"
            << "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS\r\n"
            << "Access-Control-Allow-Headers: Content-Type, Authorization\r\n"
            << "Content-Length: " << res.body.size() << "\r\n"
            << "Connection: close\r\n\r\n"
            << res.body;
        std::string resp_str = out.str();
        send(client, resp_str.data(), static_cast<int>(resp_str.size()), 0);
    }

    CLOSE_SOCKET(client);
}

int main(int argc, char* argv[]) {
    int port = 8080;
    std::string db_path = "paysafe.db";
    if (argc >= 2) port = std::atoi(argv[1]);
    if (argc >= 3) db_path = argv[2];

#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }
#endif

    Database db(db_path);
    socket_t srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv == INVALID_SOCKET) {
        std::cerr << "Socket creation failed\n";
        return 1;
    }

    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY; // Bind 0.0.0.0 for localhost, LAN & internet access
    addr.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(srv, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "Bind failed on port " << port << "\n";
        CLOSE_SOCKET(srv);
        return 1;
    }

    if (listen(srv, 64) == SOCKET_ERROR) {
        std::cerr << "Listen failed\n";
        CLOSE_SOCKET(srv);
        return 1;
    }

    std::cout << "PaySafe C++ REST API listening on http://0.0.0.0:" << port << " (DB: " << db_path << ")\n";
    std::cout.flush();

    while (true) {
        socket_t client = accept(srv, nullptr, nullptr);
        if (client != INVALID_SOCKET) {
            std::thread(handle_client, client, &db).detach();
        }
    }

    CLOSE_SOCKET(srv);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
