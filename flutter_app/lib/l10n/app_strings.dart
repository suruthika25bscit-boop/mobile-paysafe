class AppStrings {
  static String t(String lang, String key) {
    final map = lang == 'ta' ? _ta : _en;
    return map[key] ?? _en[key] ?? key;
  }

  static const Map<String, String> _en = {
    'app_name': 'PaySafe',
    'tagline': 'Smart UPI Safety & QR Verification',
    'login': 'Sign In',
    'register': 'Create Account',
    'email': 'Email Address',
    'password': 'Password',
    'name': 'Full Name',
    'phone': 'Mobile Number',
    'dashboard': 'PaySafe Dashboard',
    'safety_tips': 'UPI Safety Awareness',
    'fraud_detection': 'Fraud Detection & Prevention',
    'quiz': 'Interactive Safety Quiz',
    'qr_scanner': 'Real-Time QR Scanner',
    'rights_help': 'User Rights & Help Centre',
    'search': 'Search',
    'bookmarks': 'Bookmarks',
    'notifications': 'Notifications',
    'profile': 'Profile & Settings',
    'helpline': 'Cybercrime Helpline: 1930',
    'logout': 'Logout',
    'language': 'Language',
  };

  static const Map<String, String> _ta = {
    'app_name': 'PaySafe',
    'tagline': 'பாதுகாப்பான UPI விழிப்புணர்வு & QR சரிபார்ப்பு',
    'login': 'உள்நுழைய',
    'register': 'புதிய கணக்கு',
    'email': 'மின்னஞ்சல் முகவரி',
    'password': 'கடவுச்சொல்',
    'name': 'முழுப் பெயர்',
    'phone': 'கைபேசி எண்',
    'dashboard': 'PaySafe முகப்பு',
    'safety_tips': 'UPI பாதுகாப்பு விழிப்புணர்வு',
    'fraud_detection': 'மோசடி கண்டறிதல் & தடுப்பு',
    'quiz': 'பாதுகாப்பு வினாடி வினா',
    'qr_scanner': 'QR ஸ்கேனர் & பாதுகாப்பு',
    'rights_help': 'பயனர் உரிமைகள் & உதவி மையம்',
    'search': 'தேடுக',
    'bookmarks': 'சேமித்தவை',
    'notifications': 'அறிவிப்புகள்',
    'profile': 'சுயவிவரம் & அமைப்புகள்',
    'helpline': 'சைபர் உதவி எண்: 1930',
    'logout': 'வெளியேறு',
    'language': 'மொழி',
  };
}
