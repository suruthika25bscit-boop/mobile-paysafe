import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../l10n/app_strings.dart';
import '../providers/app_state.dart';
import '../theme/app_theme.dart';

class QuizScreen extends StatefulWidget {
  const QuizScreen({super.key});

  @override
  State<QuizScreen> createState() => _QuizScreenState();
}

class _QuizScreenState extends State<QuizScreen> {
  List<dynamic> _questions = [];
  List<dynamic> _history = [];
  List<int> _selected = [];
  Map<String, dynamic>? _result;
  bool _loading = true;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    final api = context.read<AppState>().api;
    try {
      final qs = await api.getQuizQuestions();
      List<dynamic> hist = [];
      try {
        hist = await api.getQuizHistory();
      } catch (_) {}
      if (mounted) {
        setState(() {
          _questions = qs;
          _history = hist;
          _selected = List.filled(qs.length, -1);
          _loading = false;
        });
      }
    } catch (_) {
      if (mounted) setState(() => _loading = false);
    }
  }

  Future<void> _submit() async {
    if (_selected.contains(-1)) {
      ScaffoldMessenger.of(context).showSnackBar(const SnackBar(content: Text('Please answer all questions.')));
      return;
    }
    final api = context.read<AppState>().api;
    final res = await api.submitQuiz(_selected);
    List<dynamic> hist = _history;
    try {
      hist = await api.getQuizHistory();
    } catch (_) {}
    if (mounted) {
      setState(() {
        _result = res;
        _history = hist;
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    final lang = context.watch<AppState>().language;
    return Scaffold(
      appBar: AppBar(title: Text(AppStrings.t(lang, 'quiz'))),
      body: _loading
          ? const Center(child: CircularProgressIndicator())
          : ListView(
              padding: const EdgeInsets.all(16),
              children: [
                if (_result != null)
                  Container(
                    padding: const EdgeInsets.all(18),
                    margin: const EdgeInsets.only(bottom: 16),
                    decoration: BoxDecoration(color: AppTheme.lightBlue, borderRadius: BorderRadius.circular(16)),
                    child: Column(
                      children: [
                        Text(
                          'Score: ${_result!['score']} / ${_result!['total']} (${_result!['percentage']}%)',
                          style: const TextStyle(fontSize: 20, fontWeight: FontWeight.bold, color: AppTheme.primaryBlue),
                        ),
                        const SizedBox(height: 6),
                        Text(_result!['percentage'] >= 80 ? 'Excellent UPI Safety Awareness!' : 'Review the explanations below to stay safe.'),
                      ],
                    ),
                  ),
                ...List.generate(_questions.length, (qi) {
                  final q = _questions[qi];
                  final qText = lang == 'ta' ? q['question_ta'] : q['question_en'];
                  final opts = (lang == 'ta' ? q['options_ta'] : q['options_en']) as List<dynamic>;
                  final correctIdx = q['correct_index'] as int;
                  final expl = lang == 'ta' ? q['explanation_ta'] : q['explanation_en'];

                  return Card(
                    margin: const EdgeInsets.only(bottom: 14),
                    child: Padding(
                      padding: const EdgeInsets.all(16),
                      child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        children: [
                          Text('Q${qi + 1}. $qText', style: const TextStyle(fontWeight: FontWeight.bold, fontSize: 15)),
                          const SizedBox(height: 8),
                          ...List.generate(opts.length, (oi) {
                            return RadioListTile<int>(
                              value: oi,
                              groupValue: _selected[qi],
                              title: Text(opts[oi].toString()),
                              onChanged: _result != null ? null : (v) => setState(() => _selected[qi] = v ?? -1),
                            );
                          }),
                          if (_result != null) ...[
                            const Divider(),
                            Text(
                              _selected[qi] == correctIdx ? 'Correct! $expl' : 'Answer: ${opts[correctIdx]} — $expl',
                              style: TextStyle(color: _selected[qi] == correctIdx ? Colors.green.shade700 : Colors.red.shade700),
                            ),
                          ],
                        ],
                      ),
                    ),
                  );
                }),
                if (_result == null)
                  ElevatedButton(onPressed: _submit, child: Text(lang == 'ta' ? 'விடையைச் சமர்ப்பிக்கவும்' : 'Submit Quiz'))
                else
                  ElevatedButton(
                    onPressed: () => setState(() {
                      _result = null;
                      _selected = List.filled(_questions.length, -1);
                    }),
                    child: Text(lang == 'ta' ? 'மீண்டும் முயற்சிக்கவும்' : 'Retake Quiz'),
                  ),
                const SizedBox(height: 24),
                Text(
                  lang == 'ta' ? 'முந்தைய வினாடி வினா மதிப்பெண்கள்' : 'Past Quiz Score History',
                  style: const TextStyle(fontSize: 17, fontWeight: FontWeight.bold, color: AppTheme.textDark),
                ),
                const SizedBox(height: 8),
                if (_history.isEmpty)
                  Card(
                    child: Padding(
                      padding: const EdgeInsets.all(16),
                      child: Text(lang == 'ta' ? 'இதுவரை மதிப்பெண் வரலாறு இல்லை.' : 'No quiz attempts recorded yet.'),
                    ),
                  )
                else
                  ..._history.map((h) {
                    final pct = h['percentage'] ?? 0;
                    return Card(
                      margin: const EdgeInsets.only(bottom: 8),
                      child: ListTile(
                        leading: CircleAvatar(
                          backgroundColor: AppTheme.lightBlue,
                          child: Text('$pct%', style: const TextStyle(fontSize: 12, fontWeight: FontWeight.bold, color: AppTheme.primaryBlue)),
                        ),
                        title: Text('Score: ${h['score']} / ${h['total']}'),
                        subtitle: Text('${h['taken_at'] ?? ''}'),
                      ),
                    );
                  }),
              ],
            ),
    );
  }
}
