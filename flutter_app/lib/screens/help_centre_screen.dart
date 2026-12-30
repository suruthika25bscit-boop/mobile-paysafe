import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import 'package:url_launcher/url_launcher.dart';
import '../providers/app_state.dart';
import '../theme/app_theme.dart';

class HelpCentreScreen extends StatefulWidget {
  const HelpCentreScreen({super.key});

  @override
  State<HelpCentreScreen> createState() => _HelpCentreScreenState();
}

class _HelpCentreScreenState extends State<HelpCentreScreen> {
  List<dynamic> _faqs = [];
  bool _loading = true;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    try {
      final list = await context.read<AppState>().api.getFaqs();
      if (mounted) setState(() { _faqs = list; _loading = false; });
    } catch (_) {
      if (mounted) setState(() => _loading = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final lang = context.watch<AppState>().language;
    return Scaffold(
      appBar: AppBar(title: const Text('Help Centre & FAQs')),
      body: _loading
          ? const Center(child: CircularProgressIndicator())
          : ListView(
              padding: const EdgeInsets.all(16),
              children: [
                Card(
                  color: AppTheme.lightBlue,
                  child: Padding(
                    padding: const EdgeInsets.all(16),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        const Text('Official Complaint Channels', style: TextStyle(fontSize: 17, fontWeight: FontWeight.bold, color: AppTheme.primaryBlue)),
                        const SizedBox(height: 8),
                        const Text('• National Cybercrime Helpline: 1930\n• National Portal: https://cybercrime.gov.in\n• NPCI UPI Dispute: Use "Raise Dispute" inside your UPI app with UTR ID.'),
                        const SizedBox(height: 12),
                        Row(
                          children: [
                            Expanded(
                              child: ElevatedButton.icon(
                                onPressed: () => launchUrl(Uri.parse('tel:1930')),
                                icon: const Icon(Icons.call),
                                label: const Text('Call 1930'),
                              ),
                            ),
                            const SizedBox(width: 10),
                            Expanded(
                              child: OutlinedButton.icon(
                                onPressed: () => launchUrl(Uri.parse('https://cybercrime.gov.in'), mode: LaunchMode.externalApplication),
                                icon: const Icon(Icons.open_in_new),
                                label: const Text('Portal'),
                              ),
                            ),
                          ],
                        ),
                      ],
                    ),
                  ),
                ),
                const SizedBox(height: 16),
                const Text('Frequently Asked Questions', style: TextStyle(fontSize: 17, fontWeight: FontWeight.bold)),
                const SizedBox(height: 8),
                ..._faqs.map((f) {
                  final q = lang == 'ta' ? f['question_ta'] : f['question_en'];
                  final a = lang == 'ta' ? f['answer_ta'] : f['answer_en'];
                  return Card(
                    margin: const EdgeInsets.only(bottom: 10),
                    child: ExpansionTile(
                      title: Text(q ?? '', style: const TextStyle(fontWeight: FontWeight.w600)),
                      children: [
                        Padding(
                          padding: const EdgeInsets.fromLTRB(16, 0, 16, 16),
                          child: Text(a ?? '', style: const TextStyle(color: AppTheme.textMuted)),
                        ),
                      ],
                    ),
                  );
                }),
              ],
            ),
    );
  }
}
