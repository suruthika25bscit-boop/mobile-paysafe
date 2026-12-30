# PaySafe — UPI Safety Awareness & QR Verification

**PaySafe** is a full-stack **Flutter + C++17 + SQLite3** mobile application for UPI safety awareness, fraud detection education, interactive quizzes, and real-time UPI QR risk analysis, with bilingual **English & Tamil** support.

## Architecture

- **Frontend (`flutter_app/`)**: Flutter Material 3 blue-and-white responsive UI, `provider` state management, `flutter_secure_storage` token & scan cache, `mobile_scanner` real-time camera QR scanning, and in-app server switcher for Localhost / LAN / Internet.
- **Backend (`backend/`)**: Multi-threaded C++17 HTTP/1.1 REST API (`src/server.cpp`) with Winsock2, SHA-256 salted password hashing (`include/auth.hpp`), UPI QR payload risk analyzer (`include/qr_analyzer.hpp`), and SQLite3 persistence (`include/db.hpp`).
- **Launcher (`start_paysafe.bat`)**: Double-click Windows batch script to build/start the C++ backend on `0.0.0.0:8080`, display Localhost & LAN URLs, and launch the Flutter app.

## Quick Start

### 1. Build & Test the C++ Backend
```powershell
cd backend
.\build.bat
python tests\test_api.py
```

### 2. Double-Click Launcher
Double-click `start_paysafe.bat` to start `paysafe_server.exe` on `0.0.0.0:8080`.

### 3. Run or Build the Flutter App (requires Flutter SDK + Android SDK)
```powershell
cd flutter_app
flutter pub get
flutter run
flutter build apk --release
```

## Network Configuration (Localhost, LAN, Internet)
- **Localhost**: `http://127.0.0.1:8080`
- **Android Emulator**: `http://10.0.2.2:8080`
- **LAN (Physical Devices on same Wi-Fi)**: `http://<YOUR_PC_IPv4>:8080` (open TCP 8080 in Windows Firewall)
- **Internet**: Tunnel port 8080 using ngrok or Cloudflare Tunnel and paste the HTTPS URL into **Profile & Settings -> Backend Server**.

## Demo Account
- **Email**: `demo@paysafe.in`
- **Password**: `PaySafe@123`

## REST API Endpoints
- `GET /api/health`
- `POST /api/auth/register`, `POST /api/auth/login`, `POST /api/auth/logout`
- `GET /api/profile`, `PUT /api/profile`
- `GET /api/dashboard`
- `GET /api/tips`, `GET /api/fraud-guides`, `GET /api/rights`, `GET /api/faqs`
- `GET /api/quiz/questions`, `POST /api/quiz/submit`, `GET /api/quiz/history`
- `POST /api/qr/analyze`, `GET /api/qr/history`
- `GET /api/bookmarks`, `POST /api/bookmarks/toggle`
- `GET /api/notifications`, `POST /api/notifications/read`
- `GET /api/search?q=...`
