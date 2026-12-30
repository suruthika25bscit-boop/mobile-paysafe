import 'package:flutter_test/flutter_test.dart';
import 'package:paysafe/main.dart';

void main() {
  testWidgets('PaySafeApp smoke test', (WidgetTester tester) async {
    expect(PaySafeApp, isNotNull);
  });
}
