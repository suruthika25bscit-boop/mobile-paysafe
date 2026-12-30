import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../l10n/app_strings.dart';
import '../providers/app_state.dart';

class SearchScreen extends StatefulWidget {
  const SearchScreen({super.key});

  @override
  State<SearchScreen> createState() => _SearchScreenState();
}

class _SearchScreenState extends State<SearchScreen> {
  final _query = TextEditingController();
  List<dynamic> _results = [];
  bool _loading = false;

  Future<void> _runSearch(String q) async {
    setState(() => _loading = true);
    try {
      final res = await context.read<AppState>().api.search(q.trim());
      if (mounted) setState(() { _results = res; _loading = false; });
    } catch (_) {
      if (mounted) setState(() => _loading = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final lang = context.watch<AppState>().language;
    return Scaffold(
      appBar: AppBar(title: Text(AppStrings.t(lang, 'search'))),
      body: Column(
        children: [
          Padding(
            padding: const EdgeInsets.all(16),
            child: TextField(
              controller: _query,
              onSubmitted: _runSearch,
              decoration: InputDecoration(
                hintText: 'Search UPI tips, frauds, FAQs, rights...',
                suffixIcon: IconButton(icon: const Icon(Icons.search), onPressed: () => _runSearch(_query.text)),
              ),
            ),
          ),
          if (_loading) const LinearProgressIndicator(),
          Expanded(
            child: ListView.builder(
              padding: const EdgeInsets.symmetric(horizontal: 16),
              itemCount: _results.length,
              itemBuilder: (_, i) {
                final r = _results[i];
                return Card(
                  margin: const EdgeInsets.only(bottom: 10),
                  child: ListTile(
                    title: Text(r['title_en'] ?? ''),
                    subtitle: Text(r['summary_en'] ?? ''),
                    trailing: Chip(label: Text((r['type'] ?? '').toString().toUpperCase())),
                  ),
                );
              },
            ),
          ),
        ],
      ),
    );
  }
}
