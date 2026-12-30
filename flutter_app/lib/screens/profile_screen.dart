import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../config/api_config.dart';
import '../l10n/app_strings.dart';
import '../providers/app_state.dart';
import '../theme/app_theme.dart';
import 'login_screen.dart';

class ProfileScreen extends StatefulWidget {
  const ProfileScreen({super.key});

  @override
  State<ProfileScreen> createState() => _ProfileScreenState();
}

class _ProfileScreenState extends State<ProfileScreen> {
  late TextEditingController _urlController;
  String? _status;

  @override
  void initState() {
    super.initState();
    _urlController = TextEditingController(text: context.read<AppState>().baseUrl);
  }

  Future<void> _testConnection() async {
    final state = context.read<AppState>();
    await state.setBaseUrl(_urlController.text);
    try {
      final res = await state.api.health();
      setState(() => _status = 'Connected: ${res['service']}');
    } catch (e) {
      setState(() => _status = 'Failed: $e');
    }
  }

  @override
  Widget build(BuildContext context) {
    final state = context.watch<AppState>();
    final lang = state.language;
    final user = state.user;

    return Scaffold(
      appBar: AppBar(title: Text(AppStrings.t(lang, 'profile'))),
      body: ListView(
        padding: const EdgeInsets.all(16),
        children: [
          Card(
            child: ListTile(
              leading: const CircleAvatar(backgroundColor: AppTheme.lightBlue, child: Icon(Icons.person, color: AppTheme.primaryBlue)),
              title: Text(user?['name'] ?? 'Guest'),
              subtitle: Text('${user?['email'] ?? ''}\n${user?['phone'] ?? ''}'),
              isThreeLine: true,
            ),
          ),
          const SizedBox(height: 16),
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(AppStrings.t(lang, 'language'), style: const TextStyle(fontWeight: FontWeight.bold, fontSize: 16)),
                  const SizedBox(height: 8),
                  SegmentedButton<String>(
                    segments: const [
                      ButtonSegment(value: 'en', label: Text('English')),
                      ButtonSegment(value: 'ta', label: Text('தமிழ் (Tamil)')),
                    ],
                    selected: {lang},
                    onSelectionChanged: (s) => state.setLanguage(s.first),
                  ),
                ],
              ),
            ),
          ),
          const SizedBox(height: 16),
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  const Text('Backend Server (Localhost / LAN / Internet)', style: TextStyle(fontWeight: FontWeight.bold, fontSize: 16)),
                  const SizedBox(height: 10),
                  TextField(
                    controller: _urlController,
                    decoration: const InputDecoration(labelText: 'C++ API Base URL'),
                  ),
                  const SizedBox(height: 10),
                  Wrap(
                    spacing: 8,
                    runSpacing: 6,
                    children: ApiConfig.presets.entries
                        .map((e) => ActionChip(
                              label: Text(e.key, style: const TextStyle(fontSize: 12)),
                              onPressed: () => setState(() => _urlController.text = e.value),
                            ))
                        .toList(),
                  ),
                  const SizedBox(height: 12),
                  ElevatedButton(onPressed: _testConnection, child: const Text('Save & Test C++ Backend')),
                  if (_status != null) ...[
                    const SizedBox(height: 8),
                    Text(_status!, style: TextStyle(color: _status!.startsWith('Connected') ? Colors.green : Colors.red)),
                  ],
                ],
              ),
            ),
          ),
          const SizedBox(height: 20),
          OutlinedButton.icon(
            onPressed: () async {
              await state.logout();
              if (!context.mounted) return;
              Navigator.of(context).pushAndRemoveUntil(
                MaterialPageRoute(builder: (_) => const LoginScreen()),
                (_) => false,
              );
            },
            icon: const Icon(Icons.logout, color: Colors.red),
            label: Text(AppStrings.t(lang, 'logout'), style: const TextStyle(color: Colors.red)),
          ),
        ],
      ),
    );
  }
}
