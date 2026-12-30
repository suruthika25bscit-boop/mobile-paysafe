import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../l10n/app_strings.dart';
import '../providers/app_state.dart';
import '../theme/app_theme.dart';
import 'help_centre_screen.dart';

class RightsGuidelinesScreen extends StatefulWidget {
  const RightsGuidelinesScreen({super.key});

  @override
  State<RightsGuidelinesScreen> createState() => _RightsGuidelinesScreenState();
}

class _RightsGuidelinesScreenState extends State<RightsGuidelinesScreen> {
  List<dynamic> _rights = [];
  bool _loading = true;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    try {
      final list = await context.read<AppState>().api.getRights();
      if (mounted) setState(() { _rights = list; _loading = false; });
    } catch (_) {
      if (mounted) setState(() => _loading = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final lang = context.watch<AppState>().language;
    return Scaffold(
      appBar: AppBar(title: Text(AppStrings.t(lang, 'rights_help'))),
      body: _loading
          ? const Center(child: CircularProgressIndicator())
          : ListView(
              padding: const EdgeInsets.all(16),
              children: [
                ..._rights.map((r) {
                  final title = lang == 'ta' ? r['title_ta'] : r['title_en'];
                  final desc = lang == 'ta' ? r['description_ta'] : r['description_en'];
                  return Card(
                    margin: const EdgeInsets.only(bottom: 12),
                    child: Padding(
                      padding: const EdgeInsets.all(16),
                      child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        children: [
                          Chip(label: Text(r['section'] ?? ''), backgroundColor: AppTheme.lightBlue),
                          const SizedBox(height: 6),
                          Text(title ?? '', style: const TextStyle(fontSize: 16, fontWeight: FontWeight.bold)),
                          const SizedBox(height: 6),
                          Text(desc ?? '', style: const TextStyle(color: AppTheme.textMuted, height: 1.4)),
                        ],
                      ),
                    ),
                  );
                }),
                const SizedBox(height: 8),
                ElevatedButton.icon(
                  onPressed: () => Navigator.push(context, MaterialPageRoute(builder: (_) => const HelpCentreScreen())),
                  icon: const Icon(Icons.help_outline),
                  label: const Text('Open Help Centre, FAQs & 1930 Complaint Guide'),
                ),
              ],
            ),
    );
  }
}
