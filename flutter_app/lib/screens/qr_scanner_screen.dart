import 'package:flutter/material.dart';
import 'package:mobile_scanner/mobile_scanner.dart';
import 'package:provider/provider.dart';
import '../l10n/app_strings.dart';
import '../providers/app_state.dart';
import '../theme/app_theme.dart';

class QrScannerScreen extends StatefulWidget {
  const QrScannerScreen({super.key});

  @override
  State<QrScannerScreen> createState() => _QrScannerScreenState();
}

class _QrScannerScreenState extends State<QrScannerScreen> {
  final _manualController = TextEditingController();
  bool _cameraActive = false;
  bool _analyzing = false;
  Map<String, dynamic>? _analysis;
  List<dynamic> _history = [];

  @override
  void initState() {
    super.initState();
    _loadHistory();
  }

  Future<void> _loadHistory() async {
    final state = context.read<AppState>();
    try {
      final h = await state.api.getQrHistory();
      if (mounted) setState(() => _history = h);
    } catch (_) {
      if (mounted) setState(() => _history = state.localScanCache);
    }
  }

  Future<void> _analyzePayload(String payload) async {
    if (payload.trim().isEmpty || _analyzing) return;
    setState(() {
      _analyzing = true;
      _cameraActive = false;
    });
    final state = context.read<AppState>();
    try {
      final res = await state.api.analyzeQr(payload.trim());
      await state.cacheScanLocally({'raw_payload': payload.trim(), ...res});
      if (mounted) {
        setState(() => _analysis = res);
        _loadHistory();
      }
    } catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(SnackBar(content: Text('Error: $e')));
      }
    } finally {
      if (mounted) setState(() => _analyzing = false);
    }
  }

  Color _riskColor(String? risk) {
    switch (risk) {
      case 'HIGH_RISK':
        return Colors.red.shade700;
      case 'WARNING':
        return Colors.orange.shade800;
      default:
        return Colors.green.shade700;
    }
  }

  @override
  Widget build(BuildContext context) {
    final lang = context.watch<AppState>().language;
    return Scaffold(
      appBar: AppBar(title: Text(AppStrings.t(lang, 'qr_scanner'))),
      body: ListView(
        padding: const EdgeInsets.all(16),
        children: [
          Container(
            padding: const EdgeInsets.all(14),
            decoration: BoxDecoration(color: AppTheme.lightBlue, borderRadius: BorderRadius.circular(14)),
            child: const Row(
              children: [
                Icon(Icons.info_outline, color: AppTheme.primaryBlue),
                SizedBox(width: 10),
                Expanded(
                  child: Text(
                    'Always verify the Payee Name & VPA before entering your UPI PIN. Never scan a QR to receive money.',
                    style: TextStyle(fontSize: 13),
                  ),
                ),
              ],
            ),
          ),
          const SizedBox(height: 14),
          ElevatedButton.icon(
            onPressed: () => setState(() => _cameraActive = !_cameraActive),
            icon: Icon(_cameraActive ? Icons.close : Icons.qr_code_scanner),
            label: Text(_cameraActive ? 'Close Camera Scanner' : 'Open Real-Time Camera QR Scanner'),
          ),
          if (_cameraActive) ...[
            const SizedBox(height: 12),
            SizedBox(
              height: 260,
              child: ClipRRect(
                borderRadius: BorderRadius.circular(16),
                child: MobileScanner(
                  onDetect: (capture) {
                    final code = capture.barcodes.isNotEmpty ? capture.barcodes.first.rawValue : null;
                    if (code != null) _analyzePayload(code);
                  },
                ),
              ),
            ),
          ],
          const SizedBox(height: 14),
          TextField(
            controller: _manualController,
            decoration: const InputDecoration(
              labelText: 'Or paste UPI QR payload (e.g. upi://pay?pa=...)',
              prefixIcon: Icon(Icons.link),
            ),
          ),
          const SizedBox(height: 10),
          OutlinedButton(
            onPressed: _analyzing ? null : () => _analyzePayload(_manualController.text),
            child: const Text('Analyze QR Payload'),
          ),
          if (_analysis != null) ...[
            const SizedBox(height: 16),
            Card(
              child: Padding(
                padding: const EdgeInsets.all(16),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      'Risk Level: ${_analysis!['risk_level']}',
                      style: TextStyle(fontSize: 18, fontWeight: FontWeight.bold, color: _riskColor(_analysis!['risk_level'])),
                    ),
                    const SizedBox(height: 8),
                    if ((_analysis!['upi_id'] ?? '').toString().isNotEmpty) Text('UPI ID (VPA): ${_analysis!['upi_id']}'),
                    if ((_analysis!['payee_name'] ?? '').toString().isNotEmpty) Text('Payee Name: ${_analysis!['payee_name']}'),
                    if ((_analysis!['amount'] ?? '').toString().isNotEmpty) Text('Pre-filled Amount: INR ${_analysis!['amount']}'),
                    const SizedBox(height: 8),
                    ...((_analysis!['reasons'] as List<dynamic>? ?? []).map((r) => Text('• $r'))),
                  ],
                ),
              ),
            ),
          ],
          const SizedBox(height: 20),
          const Text('Recent Scan History', style: TextStyle(fontSize: 17, fontWeight: FontWeight.bold)),
          const SizedBox(height: 8),
          ..._history.map(
            (h) => Card(
              margin: const EdgeInsets.only(bottom: 8),
              child: ListTile(
                leading: Icon(Icons.qr_code_2, color: _riskColor(h['risk_level'])),
                title: Text(h['upi_id']?.toString().isNotEmpty == true ? h['upi_id'] : h['raw_payload'] ?? ''),
                subtitle: Text('${h['risk_level']} • ${h['scanned_at'] ?? 'Local'}'),
              ),
            ),
          ),
        ],
      ),
    );
  }
}
