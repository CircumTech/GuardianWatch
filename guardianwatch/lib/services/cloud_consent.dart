import 'package:firebase_auth/firebase_auth.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../config/constants.dart';

abstract final class CloudConsent {
  static String? get account => FirebaseAuth.instance.currentUser?.uid;
  static String _key(String uid) => '${AppConstants.keyCloudSyncEnabled}.$uid';
  static Future<bool> allows(String? uid) async {
    if (uid == null || uid.isEmpty) return false;
    final prefs = await SharedPreferences.getInstance();
    return account == uid && prefs.getBool(_key(uid)) == true;
  }

  static Future<void> set(String uid, bool enabled) async {
    final prefs = await SharedPreferences.getInstance();
    if (account != uid || !await prefs.setBool(_key(uid), enabled)) {
      throw StateError('Could not save the sync preference.');
    }
  }
}
