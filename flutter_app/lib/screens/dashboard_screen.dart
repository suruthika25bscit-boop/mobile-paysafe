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
        num: '01',
        icon: Icons.lightbulb_rounded,
        title: AppStrings.t(lang, 'safety_tips'),
        subtitle: lang == 'ta' ? 'அடிப்படை UPI பாதுகாப்பு விதிகள்' : 'Core UPI & PIN awareness',
        screen: const SafetyTipsScreen(),
      ),
      (
        num: '02',
        icon: Icons.gpp_maybe_rounded,
        title: AppStrings.t(lang, 'fraud_detection'),
        subtitle: lang == 'ta' ? 'மோசடிகளை அடையாளம் காணுங்கள்' : 'Spot collect, KYC & QR scams',
        screen: const FraudDetectionScreen(),
      ),
      (
        num: '03',
        icon: Icons.quiz_rounded,
        title: AppStrings.t(lang, 'quiz'),
        subtitle: lang == 'ta' ? 'மதிப்பெண் & வரலாறு' : 'Quiz, scores & history',
        screen: const QuizScreen(),
      ),
      (
        num: '04',
        icon: Icons.qr_code_scanner_rounded,
        title: AppStrings.t(lang, 'qr_scanner'),
        subtitle: lang == 'ta' ? 'உடனடி QR பாதுகாப்பு சோதனை' : 'Scan & verify UPI QR risk',
        screen: const QrScannerScreen(),
      ),
      (
        num: '05',
        icon: Icons.balance_rounded,
        title: AppStrings.t(lang, 'rights_help'),
        subtitle: lang == 'ta' ? 'RBI உரிமைகள், FAQ & 1930' : 'RBI rights, FAQs & 1930',
        screen: const RightsGuidelinesScreen(),
      ),
    ];

    return Scaffold(
      appBar: AppBar(
        title: Row(
          children: [
            const Icon(Icons.shield_rounded, size: 24),
            const SizedBox(width: 8),
            Text(AppStrings.t(lang, 'app_name'), style: const TextStyle(fontWeight: FontWeight.bold)),
          ],
        ),
        actions: [
          TextButton(
            onPressed: () => state.setLanguage(lang == 'en' ? 'ta' : 'en'),
            child: Text(
              lang == 'en' ? 'தமிழ்' : 'EN',
              style: const TextStyle(color: Colors.white, fontWeight: FontWeight.bold),
            ),
          ),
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
                gradient: const LinearGradient(
                  colors: [AppTheme.primaryBlue, AppTheme.accentBlue],
                  begin: Alignment.topLeft,
                  end: Alignment.bottomRight,
                ),
                borderRadius: BorderRadius.circular(22),
              ),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    lang == 'ta' ? 'வணக்கம், ${state.user?['name'] ?? 'பயனர்'}' : 'Hello, ${state.user?['name'] ?? 'User'}',
                    style: const TextStyle(color: Colors.white, fontSize: 22, fontWeight: FontWeight.bold),
                  ),
                  const SizedBox(height: 6),
                  Text(
                    AppStrings.t(lang, 'tagline'),
                    style: const TextStyle(color: Colors.white70, fontSize: 13),
                  ),
                  const SizedBox(height: 16),
                  Row(
                    mainAxisAlignment: MainAxisAlignment.spaceBetween,
                    children: [
                      _statChip(lang == 'ta' ? 'சிறந்த மதிப்பெண்' : 'Best Quiz', '${_stats?['best_quiz_score'] ?? 0}%'),
                      _statChip(lang == 'ta' ? 'QR ஸ்கேன்கள்' : 'QR Scans', '${_stats?['scans_count'] ?? 0}'),
                      _statChip(lang == 'ta' ? 'குறிப்புகள்' : 'Safety Tips', '${_stats?['tips_count'] ?? 6}'),
                    ],
                  ),
                ],
              ),
            ),
            const SizedBox(height: 20),
            Text(
              lang == 'ta' ? '5 முக்கிய சேவைகள்' : '5 Core Safety Modules',
              style: const TextStyle(fontSize: 18, fontWeight: FontWeight.bold, color: AppTheme.textDark),
            ),
            const SizedBox(height: 12),
            GridView.builder(
              shrinkWrap: true,
              physics: const NeverScrollableScrollPhysics(),
              gridDelegate: const SliverGridDelegateWithMaxCrossAxisExtent(
                maxCrossAxisExtent: 260,
                mainAxisSpacing: 12,
                crossAxisSpacing: 12,
                childAspectRatio: 1.05,
              ),
              itemCount: modules.length,
              itemBuilder: (_, i) {
                final m = modules[i];
                return Card(
                  clipBehavior: Clip.antiAlias,
                  child: InkWell(
                    onTap: () => Navigator.push(context, MaterialPageRoute(builder: (_) => m.screen)).then((_) => _loadStats()),
                    child: Padding(
                      padding: const EdgeInsets.all(14),
                      child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        children: [
                          Row(
                            mainAxisAlignment: MainAxisAlignment.spaceBetween,
                            children: [
                              CircleAvatar(
                                radius: 22,
                                backgroundColor: AppTheme.lightBlue,
                                child: Icon(m.icon, color: AppTheme.primaryBlue),
                              ),
                              Container(
                                padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 3),
                                decoration: BoxDecoration(
                                  color: AppTheme.lightBlue,
                                  borderRadius: BorderRadius.circular(10),
                                ),
                                child: Text(
                                  m.num,
                                  style: const TextStyle(fontSize: 11, fontWeight: FontWeight.bold, color: AppTheme.primaryBlue),
                                ),
                              ),
                            ],
                          ),
                          const Spacer(),
                          Text(
                            m.title,
                            maxLines: 2,
                            overflow: TextOverflow.ellipsis,
                            style: const TextStyle(fontWeight: FontWeight.bold, fontSize: 15, color: AppTheme.textDark),
                          ),
                          const SizedBox(height: 4),
                          Text(
                            m.subtitle,
                            maxLines: 2,
                            overflow: TextOverflow.ellipsis,
                            style: const TextStyle(fontSize: 12, color: AppTheme.textMuted),
                          ),
                        ],
                      ),
                    ),
                  ),
                );
              },
            ),
            const SizedBox(height: 16),
            Card(
              color: AppTheme.lightBlue,
              child: ListTile(
                leading: const Icon(Icons.support_agent_rounded, color: AppTheme.primaryBlue, size: 30),
                title: Text(
                  lang == 'ta' ? 'உதவி மையம் & 1930 புகார் வழிகாட்டி' : 'Help Centre, FAQs & 1930 Helpline',
                  style: const TextStyle(fontWeight: FontWeight.bold, color: AppTheme.primaryBlue),
                ),
                subtitle: Text(AppStrings.t(lang, 'helpline')),
                trailing: const Icon(Icons.arrow_forward_ios, size: 16, color: AppTheme.primaryBlue),
                onTap: () => Navigator.push(context, MaterialPageRoute(builder: (_) => const HelpCentreScreen())),
              ),
            ),
          ],
        ),
      ),
    );
  }

  Widget _statChip(String label, String value) {
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 8),
      decoration: BoxDecoration(color: Colors.white.withValues(alpha: 0.18), borderRadius: BorderRadius.circular(14)),
      child: Column(
        children: [
          Text(value, style: const TextStyle(color: Colors.white, fontWeight: FontWeight.bold, fontSize: 17)),
          Text(label, style: const TextStyle(color: Colors.white70, fontSize: 11)),
        ],
      ),
    );
  }
}
