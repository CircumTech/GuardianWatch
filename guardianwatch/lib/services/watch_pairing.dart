import 'dart:math';

import 'package:crypto/crypto.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:flutter_secure_storage/flutter_secure_storage.dart';

import '../config/constants.dart';
import 'cloud_consent.dart';

abstract final class WatchPairing {
  static const _store = FlutterSecureStorage();
  static Future<List<int>> authenticate(
    BluetoothService service,
    String? supplied,
  ) async {
    final uid = CloudConsent.account;
    if (uid == null) throw StateError('Sign in to pair.');
    BluetoothCharacteristic char(String id) => service.characteristics
        .singleWhere((c) => c.uuid.str.toUpperCase() == id);
    final id = await char(BleConstants.deviceIdCharUuid).read();
    if (id.length != 8) throw const FormatException('Watch ID');
    final name = 'gw.watch.$uid.${id.join("-")}';
    final key = supplied ?? await _store.read(key: name);
    if (key == null || !RegExp(r'^[0-9a-fA-F]{64}$').hasMatch(key))
      throw StateError('Pairing key required.');
    final secret = [
      for (var i = 0; i < 64; i += 2)
        int.parse(key.substring(i, i + 2), radix: 16),
    ];
    final proof = char(BleConstants.authResponseCharUuid);
    final challenge = await proof.read();
    if (challenge.length != 16) throw const FormatException('Watch nonce');
    final rng = Random.secure();
    final client = List.generate(16, (_) => rng.nextInt(256));
    List<int> mac(int role) => Hmac(
      sha256,
      secret,
    ).convert([role, ...id, ...challenge, ...client]).bytes;
    await char(BleConstants.authChallengeCharUuid)
        .write([...client, ...mac(1)], withoutResponse: false);
    final expected = mac(2);
    for (var attempt = 0; attempt < 8; attempt++) {
      final response = await proof.read();
      if (response.length == 32) {
        var diff = 0;
        for (var i = 0; i < 32; i++) {
          diff |= response[i] ^ expected[i];
        }
        if (diff != 0 || uid != CloudConsent.account) break;
        if (supplied != null) await _store.write(key: name, value: key);
        return id;
      }
      await Future<void>.delayed(const Duration(milliseconds: 100));
    }
    throw StateError('Watch proof failed.');
  }
}
