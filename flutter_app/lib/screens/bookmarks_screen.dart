import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../l10n/app_strings.dart';
import '../providers/app_state.dart';

class BookmarksScreen extends StatefulWidget {
  const BookmarksScreen({super.key});

  @override
  State<BookmarksScreen> createState() => _BookmarksScreenState();
}

class _BookmarksScreenState extends State<BookmarksScreen> {
  List<dynamic> _savedTips = [];
  bool _loading = true;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    final api = context.read<AppState>().api;
    try {
      final bms = await api.getBookmarks();
      final tips = await api.getTips();
      final savedIds = bms.where((b) => b['item_type'] == 'tip').map((b) => b['item_id']).toSet();
      if (mounted) {
        setState(() {
          _savedTips = tips.where((t) => savedIds.contains(t['id'])).toList();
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
      appBar: AppBar(title: Text(AppStrings.t(lang, 'bookmarks'))),
      body: _loading
          ? const Center(child: CircularProgressIndicator())
          : _savedTips.isEmpty
              ? const Center(child: Text('No bookmarked safety tips yet.'))
              : ListView.builder(
                  padding: const EdgeInsets.all(16),
                  itemCount: _savedTips.length,
                  itemBuilder: (_, i) {
                    final t = _savedTips[i];
                    return Card(
                      margin: const EdgeInsets.only(bottom: 10),
                      child: ListTile(
                        title: Text(lang == 'ta' ? t['title_ta'] : t['title_en']),
                        subtitle: Text(lang == 'ta' ? t['summary_ta'] : t['summary_en']),
                        trailing: IconButton(
                          icon: const Icon(Icons.delete_outline),
                          onPressed: () async {
                            await context.read<AppState>().api.toggleBookmark('tip', t['id'] as int);
                            _load();
                          },
                        ),
                      ),
                    );
                  },
                ),
    );
  }
}
