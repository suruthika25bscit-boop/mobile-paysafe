#pragma once
#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace paysafe {

struct QrAnalysisResult {
    bool is_upi = false;
    std::string upi_id;
    std::string payee_name;
    std::string amount;
    std::string currency;
    std::string mode;
    std::string risk_level; // "SAFE", "WARNING", "HIGH_RISK"
    std::vector<std::string> reasons;
};

inline std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

inline std::string url_decode(const std::string& src) {
    std::string out;
    for (size_t i = 0; i < src.size(); ++i) {
        if (src[i] == '%' && i + 2 < src.size()) {
            int val = 0;
            std::istringstream iss(src.substr(i + 1, 2));
            if (iss >> std::hex >> val) {
                out.push_back(static_cast<char>(val));
                i += 2;
                continue;
            }
        } else if (src[i] == '+') {
            out.push_back(' ');
            continue;
        }
        out.push_back(src[i]);
    }
    return out;
}

inline QrAnalysisResult analyze_qr_payload(const std::string& raw) {
    QrAnalysisResult res;
    std::string lower = to_lower(raw);

    if (lower.rfind("upi://pay", 0) != 0 && lower.rfind("upi://mandate", 0) != 0) {
        res.is_upi = false;
        if (lower.rfind("http://", 0) == 0 || lower.rfind("https://", 0) == 0) {
            res.risk_level = "HIGH_RISK";
            res.reasons.push_back("External web URL detected instead of standard upi://pay QR (potential phishing link).");
        } else {
            res.risk_level = "WARNING";
            res.reasons.push_back("Not a valid UPI payment QR format (missing upi://pay prefix).");
        }
        return res;
    }

    res.is_upi = true;
    if (lower.rfind("upi://mandate", 0) == 0) {
        res.reasons.push_back("UPI Mandate / AutoPay QR detected: verify recurring debit terms before approving.");
    }

    size_t qpos = raw.find('?');
    std::map<std::string, std::string> params;
    if (qpos != std::string::npos) {
        std::istringstream ss(raw.substr(qpos + 1));
        std::string pair;
        while (std::getline(ss, pair, '&')) {
            size_t eq = pair.find('=');
            if (eq != std::string::npos) {
                std::string k = to_lower(pair.substr(0, eq));
                std::string v = url_decode(pair.substr(eq + 1));
                params[k] = v;
            }
        }
    }

    res.upi_id = params["pa"];
    res.payee_name = params["pn"];
    res.amount = params["am"];
    res.currency = params.count("cu") ? params["cu"] : "INR";
    res.mode = params["mode"];

    int risk_score = 0;

    if (res.upi_id.empty() || res.upi_id.find('@') == std::string::npos) {
        risk_score += 3;
        res.reasons.push_back("Missing or invalid Payee VPA (pa) parameter.");
    }

    if (res.payee_name.empty()) {
        risk_score += 1;
        res.reasons.push_back("Payee name (pn) is missing; verify recipient identity manually.");
    }

    if (!res.amount.empty()) {
        try {
            double amt = std::stod(res.amount);
            if (amt >= 10000.0) {
                risk_score += 2;
                res.reasons.push_back("High pre-filled amount (INR " + res.amount + ") locked in QR; verify before entering UPI PIN.");
            } else if (amt > 0) {
                res.reasons.push_back("Pre-filled amount INR " + res.amount + " detected; confirm it matches your bill.");
            }
        } catch (...) {
            risk_score += 2;
            res.reasons.push_back("Malformed amount (am) parameter in QR.");
        }
    }

    std::string check_text = to_lower(res.upi_id + " " + res.payee_name + " " + params["tn"]);
    const std::vector<std::string> suspicious_keywords = {
        "lottery", "prize", "reward", "refund", "cashback", "kyc", "claim", "winner", "urgent", "customercare", "support"
    };
    for (const auto& kw : suspicious_keywords) {
        if (check_text.find(kw) != std::string::npos) {
            risk_score += 3;
            res.reasons.push_back("Suspicious keyword '" + kw + "' found — scammers use reward/refund/KYC lures to steal money.");
            break;
        }
    }

    if (lower.find("upi://mandate") == 0) {
        risk_score += 2;
    }

    if (risk_score >= 3) {
        res.risk_level = "HIGH_RISK";
    } else if (risk_score >= 1) {
        res.risk_level = "WARNING";
    } else {
        res.risk_level = "SAFE";
        res.reasons.push_back("Standard UPI QR structure verified. Still confirm Payee Name and VPA in your UPI app before entering PIN.");
    }

    return res;
}

} // namespace paysafe
