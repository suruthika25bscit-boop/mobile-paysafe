import 'package:flutter/foundation.dart';

class ApiConfig {
  static const String envBaseUrl = String.fromEnvironment('PAYSAFE_API_URL', defaultValue: '');

  static String defaultBaseUrl() {
    if (envBaseUrl.isNotEmpty) return envBaseUrl;
    if (kIsWeb) return 'http://127.0.0.1:8080';
    if (defaultTargetPlatform == TargetPlatform.android) {
      return 'http://10.0.2.2:8080'; // Android Emulator -> host localhost
    }
    return 'http://127.0.0.1:8080';
  }

  static const Map<String, String> presets = {
    'Android Emulator (10.0.2.2)': 'http://10.0.2.2:8080',
    'Localhost (127.0.0.1)': 'http://127.0.0.1:8080',
    'LAN Wi-Fi (Example 192.168.1.100)': 'http://192.168.1.100:8080',
    'Internet / Tunnel (HTTPS)': 'https://paysafe-api.example.com',
  };
}
