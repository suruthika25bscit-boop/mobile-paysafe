#pragma once
#include <algorithm>
#include <cctype>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace paysafe {

inline std::string json_escape(const std::string& s) {
    std::ostringstream o;
    for (unsigned char c : s) {
        switch (c) {
            case '"': o << "\\\""; break;
            case '\\': o << "\\\\"; break;
            case '\b': o << "\\b"; break;
            case '\f': o << "\\f"; break;
            case '\n': o << "\\n"; break;
            case '\r': o << "\\r"; break;
            case '\t': o << "\\t"; break;
            default:
                if (c < 0x20) {
                    o << "\\u" << std::hex << std::setw(4) << std::setfill('0') << (int)c;
                } else {
                    o << c;
                }
        }
    }
    return o.str();
}

inline std::string json_str(const std::string& s) {
    return "\"" + json_escape(s) + "\"";
}

// Lightweight flat/nested JSON object parser for request bodies
class JsonParser {
public:
    static std::map<std::string, std::string> parse_object(const std::string& body) {
        std::map<std::string, std::string> result;
        size_t i = 0;
        skip_ws(body, i);
        if (i >= body.size() || body[i] != '{') return result;
        ++i;

        while (i < body.size()) {
            skip_ws(body, i);
            if (i < body.size() && body[i] == '}') break;
            if (i >= body.size() || body[i] != '"') break;
            std::string key = parse_string(body, i);
            skip_ws(body, i);
            if (i >= body.size() || body[i] != ':') break;
            ++i;
            skip_ws(body, i);
            std::string val = parse_value(body, i);
            result[key] = val;
            skip_ws(body, i);
            if (i < body.size() && body[i] == ',') {
                ++i;
            } else {
                break;
            }
        }
        return result;
    }

    static std::vector<int> parse_int_array(const std::string& arr) {
        std::vector<int> out;
        std::string cur;
        for (char c : arr) {
            if (std::isdigit((unsigned char)c) || c == '-') {
                cur.push_back(c);
            } else if (!cur.empty()) {
                try { out.push_back(std::stoi(cur)); } catch (...) {}
                cur.clear();
            }
        }
        if (!cur.empty()) {
            try { out.push_back(std::stoi(cur)); } catch (...) {}
        }
        return out;
    }

private:
    static void skip_ws(const std::string& s, size_t& i) {
        while (i < s.size() && std::isspace((unsigned char)s[i])) ++i;
    }

    static std::string parse_string(const std::string& s, size_t& i) {
        std::string out;
        if (i >= s.size() || s[i] != '"') return out;
        ++i;
        while (i < s.size()) {
            char c = s[i++];
            if (c == '"') break;
            if (c == '\\' && i < s.size()) {
                char esc = s[i++];
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default: out.push_back(esc); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return out;
    }

    static std::string parse_value(const std::string& s, size_t& i) {
        if (i >= s.size()) return "";
        if (s[i] == '"') return parse_string(s, i);
        if (s[i] == '[' || s[i] == '{') {
            char open = s[i], close = (open == '[') ? ']' : '}';
            int depth = 0;
            size_t start = i;
            bool in_str = false;
            while (i < s.size()) {
                char c = s[i++];
                if (c == '"' && (i < 2 || s[i - 2] != '\\')) in_str = !in_str;
                if (!in_str) {
                    if (c == open) ++depth;
                    else if (c == close) {
                        --depth;
                        if (depth == 0) break;
                    }
                }
            }
            return s.substr(start, i - start);
        }
        size_t start = i;
        while (i < s.size() && s[i] != ',' && s[i] != '}' && s[i] != ']' && !std::isspace((unsigned char)s[i])) {
            ++i;
        }
        return s.substr(start, i - start);
    }
};

} // namespace paysafe
