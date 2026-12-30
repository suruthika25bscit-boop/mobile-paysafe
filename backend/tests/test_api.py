import json
import os
import subprocess
import tempfile
import time
import urllib.error
import urllib.request

PORT = 18080
BASE = f"http://127.0.0.1:{PORT}"


def req(method, path, body=None, token=None):
    headers = {"Content-Type": "application/json"}
    if token:
        headers["Authorization"] = f"Bearer {token}"
    data = json.dumps(body).encode("utf-8") if body is not None else None
    r = urllib.request.Request(BASE + path, data=data, headers=headers, method=method)
    try:
        with urllib.request.urlopen(r, timeout=5) as resp:
            return resp.status, json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read().decode("utf-8"))


def main():
    exe = os.path.join(os.path.dirname(__file__), "..", "paysafe_server.exe")
    with tempfile.TemporaryDirectory() as tmp:
        db_path = os.path.join(tmp, "test_paysafe.db")
        proc = subprocess.Popen([exe, str(PORT), db_path], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        try:
            # Wait for health
            for _ in range(20):
                try:
                    st, res = req("GET", "/api/health")
                    if st == 200 and res.get("status") == "ok":
                        break
                except Exception:
                    time.sleep(0.2)
            else:
                raise RuntimeError("Server did not start")

            # 1. Register
            st, reg = req("POST", "/api/auth/register", {
                "name": "Suruthika",
                "email": "suruthika@paysafe.in",
                "phone": "9876543210",
                "password": "StrongPassword123",
                "language": "ta"
            })
            assert st == 201 and "token" in reg, (st, reg)
            token = reg["token"]

            # 2. Login
            st, log = req("POST", "/api/auth/login", {
                "email": "suruthika@paysafe.in",
                "password": "StrongPassword123"
            })
            assert st == 200 and "token" in log, (st, log)
            token = log["token"]

            # 3. Profile GET & PUT
            st, prof = req("GET", "/api/profile", token=token)
            assert st == 200 and prof["email"] == "suruthika@paysafe.in", (st, prof)
            st, upd = req("PUT", "/api/profile", {"language": "en"}, token=token)
            assert st == 200 and upd["updated"] is True

            # 4. Dashboard
            st, dash = req("GET", "/api/dashboard", token=token)
            assert st == 200 and dash["tips_count"] >= 4 and dash["helpline"] == "1930", (st, dash)

            # 5. Tips, Fraud Guides, Rights, FAQs
            st, tips = req("GET", "/api/tips")
            assert st == 200 and len(tips["tips"]) >= 4
            st, guides = req("GET", "/api/fraud-guides")
            assert st == 200 and len(guides["guides"]) >= 3
            st, rights = req("GET", "/api/rights")
            assert st == 200 and len(rights["rights"]) >= 3
            st, faqs = req("GET", "/api/faqs")
            assert st == 200 and len(faqs["faqs"]) >= 3

            # 6. Quiz questions & submit & history
            st, qs = req("GET", "/api/quiz/questions")
            assert st == 200 and len(qs["questions"]) >= 8
            correct_answers = [q["correct_index"] for q in qs["questions"]]
            st, qres = req("POST", "/api/quiz/submit", {"answers": correct_answers}, token=token)
            assert st == 200 and qres["score"] == len(correct_answers) and qres["percentage"] == 100, (st, qres)
            st, qhist = req("GET", "/api/quiz/history", token=token)
            assert st == 200 and len(qhist["history"]) == 1

            # 7. QR Analyze (Safe vs High Risk) & History
            st, qr_safe = req("POST", "/api/qr/analyze", {
                "payload": "upi://pay?pa=merchant@okaxis&pn=FreshMart&am=150&cu=INR"
            }, token=token)
            assert st == 200 and qr_safe["risk_level"] == "SAFE", (st, qr_safe)

            st, qr_bad = req("POST", "/api/qr/analyze", {
                "payload": "upi://pay?pa=lotterywinner@ybl&pn=PrizeClaim&am=25000"
            }, token=token)
            assert st == 200 and qr_bad["risk_level"] == "HIGH_RISK", (st, qr_bad)

            st, qr_hist = req("GET", "/api/qr/history", token=token)
            assert st == 200 and len(qr_hist["history"]) == 2

            # 8. Bookmarks toggle & list
            st, bm1 = req("POST", "/api/bookmarks/toggle", {"item_type": "tip", "item_id": 1}, token=token)
            assert st == 200 and bm1["bookmarked"] is True
            st, bms = req("GET", "/api/bookmarks", token=token)
            assert st == 200 and len(bms["bookmarks"]) == 1

            # 9. Notifications & mark read
            st, notifs = req("GET", "/api/notifications", token=token)
            assert st == 200 and len(notifs["notifications"]) >= 1
            st, nread = req("POST", "/api/notifications/read", {"id": 0}, token=token)
            assert st == 200 and nread["ok"] is True

            # 10. Search
            st, srch = req("GET", "/api/search?q=PIN")
            assert st == 200 and len(srch["results"]) >= 1

            # 11. Logout
            st, lo = req("POST", "/api/auth/logout", token=token)
            assert st == 200 and lo["ok"] is True

            print("ALL 11 PAYSAFE C++ BACKEND API TEST SUITES PASSED!")
        finally:
            proc.terminate()
            proc.wait(timeout=5)


if __name__ == "__main__":
    main()
