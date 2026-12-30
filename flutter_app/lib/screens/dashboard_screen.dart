import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import '../l10n/app_strings.dart';
import '../providers/app_state.dart';
import '../theme/app_theme.dart';
import 'bookmarks_screen.dart';
import 'fraud_detection_screen.dart';
import 'help_centre_screen.dart';
import 'notifications_screen.dart';
import 'profile_screen.dart';
import 'qr_scanner_screen.dart';
import 'quiz_screen.dart';
import 'rights_guidelines_screen.dart';
import 'safety_tips_screen.dart';
import 'search_screen.dart';

class DashboardScreen extends StatefulWidget {
  const DashboardScreen({super.key});

  @override
  State<DashboardScreen> createState() => _DashboardScreenState();
}

class _DashboardScreenState extends State<DashboardScreen> {
  Map<String, dynamic>? _stats;

  @override
  void initState() {
    super.initState();
    _loadStats();
  }

  Future<void> _loadStats() async {
    try {
      final data = await context.read<AppState>().api.getDashboard();
      if (mounted) setState(() => _stats = data);
    } catch (_) {}
  }

  @override
  Widget build(BuildContext context) {
    final state = context.watch<AppState>();
    final lang = state.language;
    final unread = _stats?['unread_notifications'] ?? 0;

    final modules = [
      (
        icon: Icons.lightbulb_outline_rounded,
        title: AppStrings.t(lang, 'safety_tips'),
        subtitle: lang == 'ta' ? 'அடிப்படை UPI பாதுகாப்பு விதிகள்' : 'Core UPI safety & PIN awareness',
        screen: const SafetyTipsScreen(),
      ),
      (
        icon: Icons.gpp_maybe_outlined,
        title: AppStrings.t(lang, 'fraud_detection'),
        subtitle: lang == 'ta' ? 'மோசடிகளை அடையாளம் காணுங்கள்' : 'Spot collect, KYC & QR scams',
        screen: const FraudDetectionScreen(),
      ),
      (
        icon: Icons.quiz_outlined,
        title: AppStrings.t(lang, 'quiz'),
        subtitle: lang == 'ta' ? 'மதிப்பெண் & விளக்கங்கள்' : 'Test your knowledge & track scores',
        screen: const QuizScreen(),
      ),
      (
        icon: Icons.qr_code_scanner_rounded,
        title: AppStrings.t(lang, 'qr_scanner'),
        subtitle: lang == 'ta' ? 'உடனடி QR பாதுகாப்பு சோதனை' : 'Scan & inspect UPI QR risk',
        screen: const QrScannerScreen(),
      ),
      (
        icon: Icons.balance_rounded,
        title: AppStrings.t(lang, 'rights_help'),
        subtitle: lang == 'ta' ? 'RBI உரிமைகள், FAQ & 1930' : 'RBI rights, FAQs & complaint guide',
        screen: const RightsGuidelinesScreen(),
      ),
    ];

    return Scaffold(
      appBar: AppBar(
        title: Text(AppStrings.t(lang, 'dashboard')),
        actions: [
          IconButton(
            icon: const Icon(Icons.search),
            onPressed: () => Navigator.push(context, MaterialPageRoute(builder: (_) => const SearchScreen())),
          ),
          IconButton(
            icon: const Icon(Icons.bookmark_border),
            onPressed: () => Navigator.push(context, MaterialPageRoute(builder: (_) => const BookmarksScreen())),
          ),
          IconButton(
            icon: Badge(
              isLabelVisible: unread > 0,
              label: Text('$unread'),
              child: const Icon(Icons.notifications_none),
            ),
            onPressed: () => Navigator.push(context, MaterialPageRoute(builder: (_) => const NotificationsScreen())).then((_) => _loadStats()),
          ),
          IconButton(
            icon: const Icon(Icons.person_outline),
            onPressed: () => Navigator.push(context, MaterialPageRoute(builder: (_) => const ProfileScreen())),
          ),
        ],
      ),
      body: RefreshIndicator(
        onRefresh: _loadStats,
        child: ListView(
          padding: const EdgeInsets.all(16),
          children: [
            Container(
              padding: const EdgeInsets.all(20),
              decoration: BoxDecoration(
                gradient: const LinearGradient(colors: [AppTheme.primaryBlue, AppTheme.accentBlue]),
                borderRadius: BorderRadius.circular(20),
              ),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    'Hello, ${state.user?['name'] ?? 'User'}',
                    style: const TextStyle(color: Colors.white, fontSize: 22, fontWeight: FontWeight.bold),
                  ),
                  const SizedBox(height: 6),
                  Text(
                    AppStrings.t(lang, 'helpline'),
                    style: const TextStyle(color: Colors.white70, fontSize: 14),
                  ),
                  const SizedBox(height: 14),
                  Row(
                    mainAxisAlignment: MainAxisAlignment.spaceBetween,
                    children: [
                      _statChip('Best Quiz', '${_stats?['best_quiz_score'] ?? 0}%'),
                      _statChip('QR Scans', '${_stats?['scans_count'] ?? 0}'),
                      _statChip('Tips', '${_stats?['tips_count'] ?? 4}'),
                    ],
                  ),
                ],
              ),
            ),
            const SizedBox(height: 20),
            ...modules.map(
              (m) => Card(
                margin: const EdgeInsets.only(bottom: 12),
                child: ListTile(
                  contentPadding: const EdgeInsets.symmetric(horizontal: 16, vertical: 10),
                  leading: CircleAvatar(
                    backgroundColor: AppTheme.lightBlue,
                    child: Icon(m.icon, color: AppTheme.primaryBlue),
                  ),
                  title: Text(m.title, style: const TextStyle(fontWeight: FontWeight.w600)),
                  subtitle: Text(m.subtitle),
                  trailing: const Icon(Icons.chevron_right),
                  onTap: () => Navigator.push(context, MaterialPageRoute(builder: (_) => m.screen)).then((_) => _loadStats()),
                ),
              ),
            ),
            const SizedBox(height: 8),
            OutlinedButton.icon(
              onPressed: () => Navigator.push(context, MaterialPageRoute(builder: (_) => const HelpCentreScreen())),
              icon: const Icon(Icons.support_agent),
              label: const Text('Help Centre, FAQs & Official Complaint Guide'),
            ),
          ],
        ),
      ),
    );
  }

  Widget _statChip(String label, String value) {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 8),
      decoration: BoxDecoration(color: Colors.white.withValues(alpha: 0.16), borderRadius: BorderRadius.circular(12)),
      child: Column(
        children: [
          Text(value, style: const TextStyle(color: Colors.white, fontWeight: FontWeight.bold, fontSize: 16)),
          Text(label, style: const TextStyle(color: Colors.white70, fontSize: 11)),
        ],
      ),
    );
  }
}
