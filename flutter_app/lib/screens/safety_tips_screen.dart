import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../l10n/app_strings.dart';
import '../providers/app_state.dart';
import '../theme/app_theme.dart';

class SafetyTipsScreen extends StatefulWidget {
  const SafetyTipsScreen({super.key});

  @override
  State<SafetyTipsScreen> createState() => _SafetyTipsScreenState();
}

class _SafetyTipsScreenState extends State<SafetyTipsScreen> {
  List<dynamic> _tips = [];
  Set<int> _bookmarkedIds = {};
  bool _loading = true;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    final api = context.read<AppState>().api;
    try {
      final tips = await api.getTips();
      final bms = await api.getBookmarks();
      final ids = bms.where((b) => b['item_type'] == 'tip').map<int>((b) => b['item_id'] as int).toSet();
      if (mounted) {
        setState(() {
          _tips = tips;
          _bookmarkedIds = ids;
          _loading = false;
        });
      }
    } catch (_) {
      if (mounted) setState(() => _loading = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final lang = context.watch<AppState>().language;
    return Scaffold(
      appBar: AppBar(title: Text(AppStrings.t(lang, 'safety_tips'))),
      body: _loading
          ? const Center(child: CircularProgressIndicator())
          : ListView.builder(
              padding: const EdgeInsets.all(16),
              itemCount: _tips.length,
              itemBuilder: (_, i) {
                final tip = _tips[i];
                final id = tip['id'] as int;
                final title = lang == 'ta' ? tip['title_ta'] : tip['title_en'];
                final summary = lang == 'ta' ? tip['summary_ta'] : tip['summary_en'];
                final content = lang == 'ta' ? tip['content_ta'] : tip['content_en'];
                final saved = _bookmarkedIds.contains(id);

                return Card(
                  margin: const EdgeInsets.only(bottom: 12),
                  child: Padding(
                    padding: const EdgeInsets.all(16),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Row(
                          children: [
                            Chip(
                              label: Text(tip['category'] ?? ''),
                              backgroundColor: AppTheme.lightBlue,
                            ),
                            const Spacer(),
                            IconButton(
                              icon: Icon(saved ? Icons.bookmark : Icons.bookmark_border, color: AppTheme.primaryBlue),
                              onPressed: () async {
                                final nowSaved = await context.read<AppState>().api.toggleBookmark('tip', id);
                                setState(() {
                                  if (nowSaved) {
                                    _bookmarkedIds.add(id);
                                  } else {
                                    _bookmarkedIds.remove(id);
                                  }
                                });
                              },
                            ),
                          ],
                        ),
                        const SizedBox(height: 6),
                        Text(title ?? '', style: const TextStyle(fontSize: 17, fontWeight: FontWeight.bold)),
                        const SizedBox(height: 6),
                        Text(summary ?? '', style: const TextStyle(color: AppTheme.primaryBlue, fontWeight: FontWeight.w500)),
                        const SizedBox(height: 8),
                        Text(content ?? '', style: const TextStyle(color: AppTheme.textMuted, height: 1.4)),
                      ],
                    ),
                  ),
                );
              },
            ),
    );
  }
}
