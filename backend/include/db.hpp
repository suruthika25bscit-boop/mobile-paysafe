#pragma once
#include "auth.hpp"
#include "json.hpp"
#include <mutex>
#include <sqlite3.h>
#include <stdexcept>
#include <string>
#include <vector>

namespace paysafe {

class Database {
public:
    explicit Database(const std::string& path) {
        if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
            throw std::runtime_error("Failed to open SQLite database");
        }
        exec("PRAGMA foreign_keys = ON;");
        init_schema();
        seed_if_empty();
    }

    ~Database() {
        if (db_) sqlite3_close(db_);
    }

    std::mutex& mutex() { return mtx_; }
    sqlite3* handle() { return db_; }

    void exec(const std::string& sql) {
        char* err = nullptr;
        if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
            std::string msg = err ? err : "SQLite exec error";
            sqlite3_free(err);
            throw std::runtime_error(msg);
        }
    }

    static std::string col_str(sqlite3_stmt* stmt, int idx) {
        const unsigned char* txt = sqlite3_column_text(stmt, idx);
        return txt ? reinterpret_cast<const char*>(txt) : "";
    }

private:
    sqlite3* db_ = nullptr;
    std::mutex mtx_;

    void init_schema() {
        exec(R"SQL(
            CREATE TABLE IF NOT EXISTS users (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL,
                email TEXT UNIQUE NOT NULL,
                phone TEXT DEFAULT '',
                password_hash TEXT NOT NULL,
                salt TEXT NOT NULL,
                language TEXT DEFAULT 'en',
                created_at DATETIME DEFAULT CURRENT_TIMESTAMP
            );

            CREATE TABLE IF NOT EXISTS sessions (
                token TEXT PRIMARY KEY,
                user_id INTEGER NOT NULL,
                created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS safety_tips (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                category TEXT NOT NULL,
                title_en TEXT NOT NULL,
                title_ta TEXT NOT NULL,
                summary_en TEXT NOT NULL,
                summary_ta TEXT NOT NULL,
                content_en TEXT NOT NULL,
                content_ta TEXT NOT NULL,
                severity TEXT DEFAULT 'info',
                is_featured INTEGER DEFAULT 0
            );

            CREATE TABLE IF NOT EXISTS fraud_guides (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                fraud_type TEXT NOT NULL,
                title_en TEXT NOT NULL,
                title_ta TEXT NOT NULL,
                red_flags_en TEXT NOT NULL,
                red_flags_ta TEXT NOT NULL,
                prevention_en TEXT NOT NULL,
                prevention_ta TEXT NOT NULL,
                severity TEXT DEFAULT 'high'
            );

            CREATE TABLE IF NOT EXISTS quiz_questions (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                question_en TEXT NOT NULL,
                question_ta TEXT NOT NULL,
                options_en TEXT NOT NULL,
                options_ta TEXT NOT NULL,
                correct_index INTEGER NOT NULL,
                explanation_en TEXT NOT NULL,
                explanation_ta TEXT NOT NULL
            );

            CREATE TABLE IF NOT EXISTS quiz_results (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_id INTEGER NOT NULL,
                score INTEGER NOT NULL,
                total INTEGER NOT NULL,
                percentage INTEGER NOT NULL,
                taken_at DATETIME DEFAULT CURRENT_TIMESTAMP,
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS user_rights (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                section TEXT NOT NULL,
                title_en TEXT NOT NULL,
                title_ta TEXT NOT NULL,
                description_en TEXT NOT NULL,
                description_ta TEXT NOT NULL
            );

            CREATE TABLE IF NOT EXISTS faqs (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                category TEXT NOT NULL,
                question_en TEXT NOT NULL,
                question_ta TEXT NOT NULL,
                answer_en TEXT NOT NULL,
                answer_ta TEXT NOT NULL
            );

            CREATE TABLE IF NOT EXISTS qr_scans (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_id INTEGER NOT NULL,
                raw_payload TEXT NOT NULL,
                upi_id TEXT DEFAULT '',
                payee_name TEXT DEFAULT '',
                amount TEXT DEFAULT '',
                risk_level TEXT NOT NULL,
                risk_reasons TEXT NOT NULL,
                scanned_at DATETIME DEFAULT CURRENT_TIMESTAMP,
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS bookmarks (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_id INTEGER NOT NULL,
                item_type TEXT NOT NULL,
                item_id INTEGER NOT NULL,
                created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
                UNIQUE(user_id, item_type, item_id),
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS notifications (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_id INTEGER NOT NULL,
                title_en TEXT NOT NULL,
                title_ta TEXT NOT NULL,
                body_en TEXT NOT NULL,
                body_ta TEXT NOT NULL,
                is_read INTEGER DEFAULT 0,
                created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );
        )SQL");
    }

    int count_rows(const char* table) {
        sqlite3_stmt* stmt = nullptr;
        std::string q = std::string("SELECT COUNT(*) FROM ") + table + ";";
        int count = 0;
        if (sqlite3_prepare_v2(db_, q.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            if (sqlite3_step(stmt) == SQLITE_ROW) count = sqlite3_column_int(stmt, 0);
            sqlite3_finalize(stmt);
        }
        return count;
    }

    void seed_if_empty() {
        if (count_rows("safety_tips") == 0) {
            exec(R"SQL(
                INSERT INTO safety_tips (category, title_en, title_ta, summary_en, summary_ta, content_en, content_ta, severity, is_featured) VALUES
                ('PIN Security',
                 'Never Enter UPI PIN to Receive Money',
                 'பணம் பெற UPI PIN உள்ளிட வேண்டாம்',
                 'UPI PIN is strictly required only for sending money, never for receiving.',
                 'பணம் அனுப்ப மட்டுமே UPI PIN தேவை; பணம் பெற ஒருபோதும் தேவையில்லை.',
                 'Fraudsters send collect requests or QR codes claiming you will receive a prize or refund. Entering your UPI PIN always debits your account.',
                 'பரிசு அல்லது பணம் திரும்பப் பெற UPI PIN உள்ளிடுமாறு மோசடியாளர்கள் கேட்பார்கள். PIN உள்ளிட்டால் உங்கள் கணக்கிலிருந்து பணம் கழிக்கப்படும்.',
                 'critical', 1),
                ('QR Safety',
                 'Verify Merchant Name Before Paying',
                 'பணம் செலுத்தும் முன் வணிகர் பெயரைச் சரிபார்க்கவும்',
                 'Always match the displayed payee name on your UPI app with the shop or person.',
                 'உங்கள் UPI செயலியில் தோன்றும் பெயர் கடை அல்லது நபருடன் பொருந்துகிறதா எனச் சரிபார்க்கவும்.',
                 'Stickers on physical QR standees can be replaced by scammers. Confirm the verified merchant name and VPA before approving.',
                 'கடைகளில் உள்ள QR ஸ்டிக்கர்களை மோசடியாளர்கள் மாற்றக்கூடும். பணம் அனுப்பும் முன் பெயர் மற்றும் VPA-வை உறுதிப்படுத்தவும்.',
                 'high', 1),
                ('App Hygiene',
                 'Never Share Screen or Install Remote Apps',
                 'திரையைப் பகிரவோ ரிமோட் செயலிகளை நிறுவவோ வேண்டாம்',
                 'Banks and NPCI never ask you to install AnyDesk, TeamViewer, or QuickSupport.',
                 'வங்கிகள் அல்லது NPCI ஒருபோதும் ரிமோட் செயலிகளை நிறுவச் சொல்லாது.',
                 'Screen-sharing apps expose your OTPs, UPI PIN prompts, and banking credentials in real time. Disconnect immediately if asked.',
                 'திரை பகிர்வு செயலிகள் உங்கள் OTP மற்றும் வங்கி விவரங்களை உடனடியாக வெளிப்படுத்தும். யாராவது கேட்டால் உடனே அழைப்பைத் துண்டிக்கவும்.',
                 'critical', 0),
                ('OTP & Links',
                 'Avoid Clicking Unknown Payment Links',
                 'அறியாத கட்டண இணைப்புகளைத் தவிர்க்கவும்',
                 'Check the domain and sender before opening SMS or WhatsApp payment links.',
                 'SMS அல்லது WhatsApp வழியாக வரும் அறியாத இணைப்புகளைத் திறக்காதீர்கள்.',
                 'Phishing links mimic bank portals or courier tracking pages and trick users into authorizing UPI mandates or card payments.',
                 'போலி வங்கி அல்லது கூரியர் இணைப்புகள் மூலம் உங்கள் கணக்கிலிருந்து பணம் திருடப்படலாம்.',
                 'medium', 0),
                ('UPI Limits',
                 'Set Daily Transaction Limits in Your Bank App',
                 'வங்கி செயலியில் தினசரி பரிவர்த்தனை வரம்பை அமைக்கவும்',
                 'Lower your daily UPI limit to reduce risk if your phone or credentials are ever compromised.',
                 'தினசரி UPI வரம்பைக் குறைப்பது எதிர்பாராத இழப்பைத் தடுக்க உதவும்.',
                 'Most banking apps let you cap per-transaction and daily UPI limits. Keep a practical limit and raise it only when needed.',
                 'உங்கள் வங்கி செயலியில் தினசரி மற்றும் ஒரு முறை அனுப்பும் வரம்பை தேவைக்கேற்ப குறைத்து வைக்கவும்.',
                 'info', 0),
                ('AutoPay',
                 'Review Active UPI Mandates Regularly',
                 'செயலில் உள்ள UPI AutoPay அனுமதிகளைச் சரிபார்க்கவும்',
                 'Cancel unused subscription mandates so recurring debits do not catch you off guard.',
                 'பயன்படுத்தாத சந்தா AutoPay அனுமதிகளை உடனே ரத்து செய்யவும்.',
                 'Check the Mandates / AutoPay section in your UPI app monthly and revoke any unfamiliar or expired recurring permissions.',
                 'மாதம் ஒருமுறை உங்கள் UPI செயலியில் AutoPay பகுதியைச் சரிபார்த்து தேவையற்றதை நீக்கவும்.',
                 'high', 0);
            )SQL");
        }

        if (count_rows("fraud_guides") == 0) {
            exec(R"SQL(
                INSERT INTO fraud_guides (fraud_type, title_en, title_ta, red_flags_en, red_flags_ta, prevention_en, prevention_ta, severity) VALUES
                ('Collect Request Scam',
                 'Fake Refund / OLX Buyer Collect Scam',
                 'போலி பணம் திரும்பப் பெறும் / OLX மோசடி',
                 'Caller claims to send advance payment and asks you to approve a UPI notification or scan a QR.',
                 'முன்பணம் அனுப்புவதாகக் கூறி UPI அறிவிப்பை ஏற்கவோ QR ஸ்கேன் செய்யவோ சொல்வார்கள்.',
                 'Decline unexpected collect requests immediately. Receiving money never requires PIN entry or QR scanning.',
                 'எதிர்பாராத பணக் கோரிக்கைகளை உடனே நிராகரிக்கவும். பணம் பெற PIN தேவையில்லை.',
                 'critical'),
                ('Screen Sharing Fraud',
                 'Fake Customer Care & KYC Update Scam',
                 'போலி வாடிக்கையாளர் சேவை & KYC மோசடி',
                 'Urgent threat of account/SIM block; asks to call a mobile number or install remote access app.',
                 'கணக்கு அல்லது சிம் முடக்கப்படும் என மிரட்டி ரிமோட் செயலி நிறுவச் சொல்வார்கள்.',
                 'Use only official bank app/website numbers. Never share OTP, CVV, or screen.',
                 'அதிகாரப்பூர்வ வங்கி எண்களை மட்டுமே பயன்படுத்தவும். OTP அல்லது திரையைப் பகிர வேண்டாம்.',
                 'critical'),
                ('QR Tampering',
                 'Replaced Shop QR Sticker Scam',
                 'மாற்றப்பட்ட கடை QR ஸ்டிக்கர் மோசடி',
                 'QR sticker looks pasted over an existing standee or shows an unrelated personal name.',
                 'பழைய QR மீது ஒட்டப்பட்ட ஸ்டிக்கர் அல்லது வேறு நபரின் பெயர் தோன்றும்.',
                 'Use PaySafe QR Scanner to inspect the VPA and confirm the payee name aloud with the merchant.',
                 'PaySafe QR ஸ்கேனர் மூலம் VPA மற்றும் பெயரைச் சரிபார்த்து கடைக்காரரிடம் உறுதிப்படுத்தவும்.',
                 'high'),
                ('SIM Swap',
                 'Fake Telecom / eSIM Upgrade Fraud',
                 'போலி சிம் / eSIM மேம்படுத்தல் மோசடி',
                 'Caller warns your SIM will deactivate in 2 hours and asks for an SMS forwarding code or OTP.',
                 '2 மணி நேரத்தில் சிம் முடங்கும் எனக் கூறி OTP அல்லது குறியீடு கேட்பார்கள்.',
                 'Never dial *401* or share telecom OTPs. Visit your carrier store directly for SIM issues.',
                 '*401* போன்ற குறியீடுகளை டயல் செய்யாதீர்கள்; OTP பகிர வேண்டாம்.',
                 'critical'),
                ('Parcel / Customs Scam',
                 'Fake Courier & Digital Arrest Threat',
                 'போலி கூரியர் & டிஜிட்டல் கைது மிரட்டல்',
                 'Scammer pretends to be police or customs over video call and demands UPI transfer to clear a case.',
                 'போலீஸ் அல்லது சுங்க அதிகாரி என வீடியோ காலில் மிரட்டி UPI பணம் கேட்பார்கள்.',
                 'Law enforcement never demands money over UPI or video calls. Hang up and report on 1930.',
                 'காவல்துறை ஒருபோதும் வீடியோ காலில் பணம் கேட்காது. உடனே 1930-ல் புகார் அளிக்கவும்.',
                 'critical');
            )SQL");
        }

        if (count_rows("quiz_questions") == 0) {
            exec(R"SQL(
                INSERT INTO quiz_questions (question_en, question_ta, options_en, options_ta, correct_index, explanation_en, explanation_ta) VALUES
                ('When do you need to enter your UPI PIN?',
                 'நீங்கள் எப்போது UPI PIN உள்ளிட வேண்டும்?',
                 '["To receive a refund","Only when sending money or checking balance","To verify KYC","To claim lottery prize"]',
                 '["பணம் திரும்பப் பெற","பணம் அனுப்பும்போது அல்லது இருப்பு பார்க்கும்போது மட்டுமே","KYC சரிபார்க்க","பரிசு பெற"]',
                 1,
                 'UPI PIN is only for debiting money or checking balance. Never enter it to receive money.',
                 'பணம் அனுப்பவும் இருப்பு பார்க்கவும் மட்டுமே UPI PIN பயன்படும். பணம் பெற ஒருபோதும் உள்ளிடாதீர்கள்.'),
                ('Someone sends a UPI QR code on WhatsApp to pay you for an item you are selling. What should you do?',
                 'நீங்கள் விற்கும் பொருளுக்குப் பணம் தருவதாக ஒருவர் WhatsApp-ல் QR அனுப்பினால் என்ன செய்வீர்கள்?',
                 '["Scan it and enter PIN","Reject it — receiving money does not require scanning a QR","Forward it to friends","Share your OTP"]',
                 '["ஸ்கேன் செய்து PIN உள்ளிடுவேன்","நிராகரிப்பேன் — பணம் பெற QR ஸ்கேன் செய்யத் தேவையில்லை","நண்பர்களுக்கு அனுப்புவேன்","OTP பகிர்வேன்"]',
                 1,
                 'Scanning a QR and entering PIN sends money from your account, not into it.',
                 'QR ஸ்கேன் செய்து PIN உள்ளிட்டால் உங்கள் கணக்கிலிருந்து பணம் வெளியேறும்.'),
                ('What is the national cybercrime helpline number in India for reporting UPI fraud immediately?',
                 'இந்தியாவில் UPI மோசடியை உடனே புகாரளிக்க தேசிய சைபர் குற்ற உதவி எண் என்ன?',
                 '["100","1930","108","1120"]',
                 '["100","1930","108","1120"]',
                 1,
                 'Call 1930 immediately and file a complaint at cybercrime.gov.in within the golden hour.',
                 'உடனடியாக 1930 எண்ணுக்கு அழைத்து cybercrime.gov.in தளத்தில் புகார் அளிக்கவும்.'),
                ('A caller claiming to be bank support asks you to install AnyDesk to fix a failed UPI transaction. What is this?',
                 'வங்கி ஊழியர் எனக் கூறி AnyDesk நிறுவச் சொன்னால் அது என்ன?',
                 '["Standard bank procedure","Screen-sharing fraud attempt","NPCI verification","Cashback offer"]',
                 '["வழக்கமான வங்கி நடைமுறை","திரை பகிர்வு மோசடி முயற்சி","NPCI சரிபார்ப்பு","கேஷ்பேக் சலுகை"]',
                 1,
                 'Banks never ask customers to install remote screen-sharing tools.',
                 'வங்கிகள் ஒருபோதும் ரிமோட் திரை பகிர்வு செயலிகளை நிறுவச் சொல்லாது.'),
                ('Before confirming a UPI QR payment at a shop, what must you check?',
                 'கடையில் UPI QR மூலம் பணம் செலுத்தும் முன் எதைச் சரிபார்க்க வேண்டும்?',
                 '["Only the phone battery","Payee name, VPA, and amount","Wallpaper color","Bluetooth status"]',
                 '["பேட்டரி அளவு மட்டும்","பெறுநர் பெயர், VPA மற்றும் தொகை","வால்பேப்பர் நிறம்","புளூடூத் நிலை"]',
                 1,
                 'Always verify the payee name, VPA, and amount shown inside your UPI app before entering PIN.',
                 'PIN உள்ளிடும் முன் பெறுநர் பெயர், VPA மற்றும் தொகையை எப்போதும் சரிபார்க்கவும்.'),
                ('What should you do if you receive an unexpected UPI Collect Request from an unknown ID?',
                 'அறியாத நபரிடமிருந்து எதிர்பாராத UPI பணக் கோரிக்கை வந்தால் என்ன செய்ய வேண்டும்?',
                 '["Approve it to see who it is","Decline and block the sender","Enter PIN to cancel","Forward to contacts"]',
                 '["யார் எனப் பார்க்க ஏற்பேன்","நிராகரித்து தடுப்பேன்","ரத்து செய்ய PIN உள்ளிடுவேன்","பிறருக்கு அனுப்புவேன்"]',
                 1,
                 'Decline and block unexpected collect requests immediately.',
                 'எதிர்பாராத பணக் கோரிக்கைகளை உடனே நிராகரித்துத் தடுக்கவும்.'),
                ('Which portal is India''s official website to report cyber financial fraud?',
                 'சைபர் நிதி மோசடியைப் புகாரளிக்க இந்தியாவின் அதிகாரப்பூர்வ தளம் எது?',
                 '["cybercrime.gov.in","random-help.com","upi-refund-free.in","socialmedia.com"]',
                 '["cybercrime.gov.in","random-help.com","upi-refund-free.in","socialmedia.com"]',
                 0,
                 'Always use the official government portal cybercrime.gov.in or call 1930.',
                 'எப்போதும் அரசின் அதிகாரப்பூர்வ cybercrime.gov.in தளம் அல்லது 1930 எண்ணைப் பயன்படுத்தவும்.'),
                ('If a scammer threatens "digital arrest" over a video call and asks for a UPI transfer, what is it?',
                 'வீடியோ காலில் "டிஜிட்டல் கைது" என மிரட்டி UPI பணம் கேட்டால் அது என்ன?',
                 '["A legal court order","A cyber scam — hang up and dial 1930","A bank KYC check","An RBI audit"]',
                 '["சட்டப்பூர்வ நீதிமன்ற உத்தரவு","சைபர் மோசடி — அழைப்பைத் துண்டித்து 1930 அழைக்கவும்","வங்கி KYC சோதனை","RBI தணிக்கை"]',
                 1,
                 'Government agencies never conduct arrests or demand money over video calls.',
                 'அரசு அமைப்புகள் ஒருபோதும் வீடியோ காலில் கைது செய்யவோ பணம் கேட்கவோ மாட்டாது.');
            )SQL");
        }

        if (count_rows("user_rights") == 0) {
            exec(R"SQL(
                INSERT INTO user_rights (section, title_en, title_ta, description_en, description_ta) VALUES
                ('User Rights',
                 'Zero Liability on Unauthorized Transactions Reported Promptly',
                 'உடனடி புகாரில் அங்கீகரிக்கப்படாத பரிவர்த்தனைக்கு பூஜ்ஜிய பொறுப்பு',
                 'Under RBI guidelines, if you report an unauthorized electronic banking transaction promptly (within 3 working days for third-party breach), your liability can be zero.',
                 'RBI விதிகளின்படி, அங்கீகரிக்கப்படாத பரிவர்த்தனையை உடனடியாகப் புகாரளித்தால் வாடிக்கையாளர் இழப்புப் பொறுப்பு பூஜ்ஜியமாக இருக்கலாம்.'),
                ('User Responsibilities',
                 'Protect PIN, OTP, and Device Lock',
                 'PIN, OTP மற்றும் சாதனப் பூட்டைப் பாதுகாக்கவும்',
                 'Users must never share UPI PIN, MPIN, OTP, or device access. Sharing credentials transfers liability to the user.',
                 'UPI PIN, OTP அல்லது சாதன அணுகலை ஒருபோதும் பகிரக் கூடாது.'),
                ('Digital Guidelines',
                 'Verify Before Authorizing Collect & Mandate Requests',
                 'பணக் கோரிக்கை & AutoPay அனுமதிக்கும் முன் சரிபார்க்கவும்',
                 'Always read transaction direction (Pay vs Collect), merchant name, and mandate cap before approving.',
                 'பரிவர்த்தனை வகை, வணிகர் பெயர் மற்றும் வரம்பை எப்போதும் சரிபார்க்கவும்.');
            )SQL");
        }

        if (count_rows("faqs") == 0) {
            exec(R"SQL(
                INSERT INTO faqs (category, question_en, question_ta, answer_en, answer_ta) VALUES
                ('Reporting',
                 'What should I do in the first 30 minutes after a UPI fraud?',
                 'UPI மோசடி நடந்த முதல் 30 நிமிடங்களில் என்ன செய்ய வேண்டும்?',
                 '1) Call 1930 immediately. 2) Report on cybercrime.gov.in with UTR/Transaction ID. 3) Notify your bank and freeze UPI/account if needed.',
                 '1) உடனே 1930 அழைக்கவும். 2) cybercrime.gov.in-ல் UTR எண்ணுடன் புகார் அளிக்கவும். 3) உங்கள் வங்கிக்குத் தெரிவிக்கவும்.'),
                ('QR Safety',
                 'Can scanning a QR code alone steal my money?',
                 'QR குறியீட்டை ஸ்கேன் செய்தாலே பணம் போய்விடுமா?',
                 'Scanning a UPI QR only opens payment details; money is debited only if you approve and enter your UPI PIN—unless the QR is a malicious phishing URL.',
                 'UPI QR ஸ்கேன் செய்தவுடன் பணம் போகாது; PIN உள்ளிட்டாலே பணம் கழிக்கப்படும். ஆனால் போலி இணைய இணைப்பு QR-களைத் திறக்காதீர்கள்.'),
                ('Disputes',
                 'What if money is debited but the merchant did not receive it?',
                 'பணம் கழிக்கப்பட்டு வணிகருக்குச் சேரவில்லை என்றால் என்ன செய்வது?',
                 'Raise an in-app UPI dispute using the NPCI UPI Dispute Redressal mechanism; failed transactions auto-reverse within T+1 to T+5 days.',
                 'உங்கள் UPI செயலியில் புகார் அளிக்கவும்; தோல்வியுற்ற பரிவர்த்தனை T+1 முதல் T+5 நாட்களில் திரும்ப வரும்.');
            )SQL");
        }

        // Seed default demo user so user can test immediately or register their own
        if (count_rows("users") == 0) {
            std::string salt = random_hex(16);
            std::string hash = hash_password("PaySafe@123", salt);
            sqlite3_stmt* stmt = nullptr;
            const char* sql = "INSERT INTO users (name, email, phone, password_hash, salt, language) VALUES (?, ?, ?, ?, ?, ?);";
            if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) == SQLITE_OK) {
                sqlite3_bind_text(stmt, 1, "PaySafe Demo", -1, SQLITE_STATIC);
                sqlite3_bind_text(stmt, 2, "demo@paysafe.in", -1, SQLITE_STATIC);
                sqlite3_bind_text(stmt, 3, "9876543210", -1, SQLITE_STATIC);
                sqlite3_bind_text(stmt, 4, hash.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 5, salt.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 6, "en", -1, SQLITE_STATIC);
                sqlite3_step(stmt);
                sqlite3_finalize(stmt);
            }
            exec(R"SQL(
                INSERT INTO notifications (user_id, title_en, title_ta, body_en, body_ta) VALUES
                (1, 'Welcome to PaySafe', 'PaySafe-க்கு வரவேற்கிறோம்', 'Stay alert: Never enter your UPI PIN to receive money.', 'விழிப்புடன் இருங்கள்: பணம் பெற UPI PIN உள்ளிடாதீர்கள்.'),
                (1, 'QR Safety Reminder', 'QR பாதுகாப்பு நினைவூட்டல்', 'Use the built-in QR Scanner to check suspicious payment codes.', 'சந்தேகத்திற்கிடமான QR குறியீடுகளைச் சரிபார்க்க QR ஸ்கேனரைப் பயன்படுத்துங்கள்.');
            )SQL");
        }
    }
};

} // namespace paysafe
