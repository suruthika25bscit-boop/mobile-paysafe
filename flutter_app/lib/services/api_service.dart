import 'dart:convert';
import 'package:http/http.dart' as http;

class ApiService {
  String baseUrl;
  String? token;

  ApiService({required this.baseUrl, this.token});

  Map<String, String> get _headers => {
        'Content-Type': 'application/json',
        if (token != null && token!.isNotEmpty) 'Authorization': 'Bearer $token',
      };

  Future<Map<String, dynamic>> _handle(http.Response res) async {
    final body = res.body.isNotEmpty ? jsonDecode(res.body) as Map<String, dynamic> : <String, dynamic>{};
    if (res.statusCode >= 200 && res.statusCode < 300) {
      return body;
    }
    throw Exception(body['error'] ?? 'HTTP ${res.statusCode}');
  }

  Future<Map<String, dynamic>> health() async =>
      _handle(await http.get(Uri.parse('$baseUrl/api/health')).timeout(const Duration(seconds: 5)));

  Future<Map<String, dynamic>> login(String email, String password) async => _handle(
        await http.post(
          Uri.parse('$baseUrl/api/auth/login'),
          headers: _headers,
          body: jsonEncode({'email': email, 'password': password}),
        ),
      );

  Future<Map<String, dynamic>> register({
    required String name,
    required String email,
    required String phone,
    required String password,
    required String language,
  }) async =>
      _handle(
        await http.post(
          Uri.parse('$baseUrl/api/auth/register'),
          headers: _headers,
          body: jsonEncode({
            'name': name,
            'email': email,
            'phone': phone,
            'password': password,
            'language': language,
          }),
        ),
      );

  Future<void> logout() async {
    await http.post(Uri.parse('$baseUrl/api/auth/logout'), headers: _headers);
  }

  Future<Map<String, dynamic>> getProfile() async =>
      _handle(await http.get(Uri.parse('$baseUrl/api/profile'), headers: _headers));

  Future<void> updateProfile({String? name, String? phone, String? language}) async {
    await _handle(
      await http.put(
        Uri.parse('$baseUrl/api/profile'),
        headers: _headers,
        body: jsonEncode({
          if (name != null) 'name': name,
          if (phone != null) 'phone': phone,
          if (language != null) 'language': language,
        }),
      ),
    );
  }

  Future<Map<String, dynamic>> getDashboard() async =>
      _handle(await http.get(Uri.parse('$baseUrl/api/dashboard'), headers: _headers));

  Future<List<dynamic>> getTips({String query = ''}) async {
    final uri = Uri.parse('$baseUrl/api/tips').replace(queryParameters: query.isEmpty ? null : {'q': query});
    final data = await _handle(await http.get(uri, headers: _headers));
    return data['tips'] as List<dynamic>;
  }

  Future<List<dynamic>> getFraudGuides() async {
    final data = await _handle(await http.get(Uri.parse('$baseUrl/api/fraud-guides'), headers: _headers));
    return data['guides'] as List<dynamic>;
  }

  Future<List<dynamic>> getQuizQuestions() async {
    final data = await _handle(await http.get(Uri.parse('$baseUrl/api/quiz/questions'), headers: _headers));
    return data['questions'] as List<dynamic>;
  }

  Future<Map<String, dynamic>> submitQuiz(List<int> answers) async => _handle(
        await http.post(
          Uri.parse('$baseUrl/api/quiz/submit'),
          headers: _headers,
          body: jsonEncode({'answers': answers}),
        ),
      );

  Future<List<dynamic>> getQuizHistory() async {
    final data = await _handle(await http.get(Uri.parse('$baseUrl/api/quiz/history'), headers: _headers));
    return data['history'] as List<dynamic>;
  }

  Future<List<dynamic>> getRights() async {
    final data = await _handle(await http.get(Uri.parse('$baseUrl/api/rights'), headers: _headers));
    return data['rights'] as List<dynamic>;
  }

  Future<List<dynamic>> getFaqs() async {
    final data = await _handle(await http.get(Uri.parse('$baseUrl/api/faqs'), headers: _headers));
    return data['faqs'] as List<dynamic>;
  }

  Future<Map<String, dynamic>> analyzeQr(String payload) async => _handle(
        await http.post(
          Uri.parse('$baseUrl/api/qr/analyze'),
          headers: _headers,
          body: jsonEncode({'payload': payload}),
        ),
      );

  Future<List<dynamic>> getQrHistory() async {
    final data = await _handle(await http.get(Uri.parse('$baseUrl/api/qr/history'), headers: _headers));
    return data['history'] as List<dynamic>;
  }

  Future<List<dynamic>> getBookmarks() async {
    final data = await _handle(await http.get(Uri.parse('$baseUrl/api/bookmarks'), headers: _headers));
    return data['bookmarks'] as List<dynamic>;
  }

  Future<bool> toggleBookmark(String itemType, int itemId) async {
    final data = await _handle(
      await http.post(
        Uri.parse('$baseUrl/api/bookmarks/toggle'),
        headers: _headers,
        body: jsonEncode({'item_type': itemType, 'item_id': itemId}),
      ),
    );
    return data['bookmarked'] == true;
  }

  Future<List<dynamic>> getNotifications() async {
    final data = await _handle(await http.get(Uri.parse('$baseUrl/api/notifications'), headers: _headers));
    return data['notifications'] as List<dynamic>;
  }

  Future<void> markNotificationsRead({int id = 0}) async {
    await _handle(
      await http.post(
        Uri.parse('$baseUrl/api/notifications/read'),
        headers: _headers,
        body: jsonEncode({'id': id}),
      ),
    );
  }

  Future<List<dynamic>> search(String q) async {
    final uri = Uri.parse('$baseUrl/api/search').replace(queryParameters: {'q': q});
    final data = await _handle(await http.get(uri, headers: _headers));
    return data['results'] as List<dynamic>;
  }
}
