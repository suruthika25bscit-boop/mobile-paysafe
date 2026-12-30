import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../l10n/app_strings.dart';
import '../providers/app_state.dart';
import '../theme/app_theme.dart';

class FraudDetectionScreen extends StatefulWidget {
  const FraudDetectionScreen({super.key});

  @override
  State<FraudDetectionScreen> createState() => _FraudDetectionScreenState();
}

class _FraudDetectionScreenState extends State<FraudDetectionScreen> {
  List<dynamic> _guides = [];
  bool _loading = true;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    try {
      final guides = await context.read<AppState>().api.getFraudGuides();
      if (mounted) setState(() { _guides = guides; _loading = false; });
    } catch (_) {
      if (mounted) setState(() => _loading = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final lang = context.watch<AppState>().language;
    return Scaffold(
      appBar: AppBar(title: Text(AppStrings.t(lang, 'fraud_detection'))),
      body: _loading
          ? const Center(child: CircularProgressIndicator())
          : ListView.builder(
              padding: const EdgeInsets.all(16),
              itemCount: _guides.length,
              itemBuilder: (_, i) {
                final g = _guides[i];
                final title = lang == 'ta' ? g['title_ta'] : g['title_en'];
                final redFlags = lang == 'ta' ? g['red_flags_ta'] : g['red_flags_en'];
                final prevention = lang == 'ta' ? g['prevention_ta'] : g['prevention_en'];
                return Card(
                  margin: const EdgeInsets.only(bottom: 12),
                  child: Padding(
                    padding: const EdgeInsets.all(16),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Row(
                          children: [
                            const Icon(Icons.warning_amber_rounded, color: Colors.redAccent),
                            const SizedBox(width: 8),
                            Expanded(
                              child: Text(g['fraud_type'] ?? '', style: const TextStyle(color: Colors.redAccent, fontWeight: FontWeight.bold)),
                            ),
                          ],
                        ),
                        const SizedBox(height: 8),
                        Text(title ?? '', style: const TextStyle(fontSize: 17, fontWeight: FontWeight.bold)),
                        const SizedBox(height: 10),
                        Text('Red Flags:', style: const TextStyle(fontWeight: FontWeight.w600, color: AppTheme.textDark)),
                        Text(redFlags ?? '', style: const TextStyle(color: AppTheme.textMuted)),
                        const SizedBox(height: 8),
                        Text('How to Prevent:', style: const TextStyle(fontWeight: FontWeight.w600, color: AppTheme.primaryBlue)),
                        Text(prevention ?? '', style: const TextStyle(color: AppTheme.textDark)),
                      ],
                    ),
                  ),
                );
              },
            ),
    );
  }
}
