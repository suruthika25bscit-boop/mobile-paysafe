import 'dart:convert';
import 'package:flutter/foundation.dart';
import 'package:flutter_secure_storage/flutter_secure_storage.dart';
import 'package:shared_preferences/shared_preferences.dart';
import '../config/api_config.dart';
import '../services/api_service.dart';

class AppState extends ChangeNotifier {
  final FlutterSecureStorage _secure = const FlutterSecureStorage();
  late ApiService api;

  String _language = 'en';
  String _baseUrl = ApiConfig.defaultBaseUrl();
  String? _token;
  Map<String, dynamic>? _user;
  bool _onboardingDone = false;
  bool _initialized = false;
  List<Map<String, dynamic>> _localScanCache = [];

  AppState() {
    api = ApiService(baseUrl: _baseUrl);
  }

  String get language => _language;
  String get baseUrl => _baseUrl;
  String? get token => _token;
  Map<String, dynamic>? get user => _user;
  bool get isAuthenticated => _token != null && _token!.isNotEmpty;
  bool get onboardingDone => _onboardingDone;
  bool get initialized => _initialized;
  List<Map<String, dynamic>> get localScanCache => _localScanCache;

  Future<void> init() async {
    final prefs = await SharedPreferences.getInstance();
    _language = prefs.getString('language') ?? 'en';
    _onboardingDone = prefs.getBool('onboarding_done') ?? false;
    final savedUrl = prefs.getString('api_base_url');
    if (savedUrl != null && savedUrl.isNotEmpty) {
      _baseUrl = savedUrl;
    }
    _token = await _secure.read(key: 'auth_token');
    final cachedScans = await _secure.read(key: 'qr_scan_cache');
    if (cachedScans != null && cachedScans.isNotEmpty) {
      _localScanCache = List<Map<String, dynamic>>.from(jsonDecode(cachedScans));
    }
    api = ApiService(baseUrl: _baseUrl, token: _token);

    if (_token != null && _token!.isNotEmpty) {
      try {
        _user = await api.getProfile();
      } catch (_) {
        _user = null;
      }
    }
    _initialized = true;
    notifyListeners();
  }

  Future<void> completeOnboarding() async {
    _onboardingDone = true;
    final prefs = await SharedPreferences.getInstance();
    await prefs.setBool('onboarding_done', true);
    notifyListeners();
  }

  Future<void> setLanguage(String lang) async {
    _language = lang;
    final prefs = await SharedPreferences.getInstance();
    await prefs.setString('language', lang);
    if (isAuthenticated) {
      try {
        await api.updateProfile(language: lang);
      } catch (_) {}
    }
    notifyListeners();
  }

  Future<void> setBaseUrl(String url) async {
    _baseUrl = url.trim().replaceAll(RegExp(r'/+$'), '');
    final prefs = await SharedPreferences.getInstance();
    await prefs.setString('api_base_url', _baseUrl);
    api = ApiService(baseUrl: _baseUrl, token: _token);
    notifyListeners();
  }

  Future<void> login(String email, String password) async {
    final res = await api.login(email, password);
    _token = res['token'] as String;
    _user = res['user'] as Map<String, dynamic>;
    api.token = _token;
    await _secure.write(key: 'auth_token', value: _token);
    notifyListeners();
  }

  Future<void> register({
    required String name,
    required String email,
    required String phone,
    required String password,
  }) async {
    final res = await api.register(
      name: name,
      email: email,
      phone: phone,
      password: password,
      language: _language,
    );
    _token = res['token'] as String;
    _user = res['user'] as Map<String, dynamic>;
    api.token = _token;
    await _secure.write(key: 'auth_token', value: _token);
    notifyListeners();
  }

  Future<void> cacheScanLocally(Map<String, dynamic> scan) async {
    _localScanCache.insert(0, scan);
    if (_localScanCache.length > 30) {
      _localScanCache = _localScanCache.sublist(0, 30);
    }
    await _secure.write(key: 'qr_scan_cache', value: jsonEncode(_localScanCache));
    notifyListeners();
  }

  Future<void> logout() async {
    try {
      await api.logout();
    } catch (_) {}
    _token = null;
    _user = null;
    api.token = null;
    await _secure.delete(key: 'auth_token');
    notifyListeners();
  }
}
