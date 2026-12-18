import 'dart:typed_data';

import '../lib/analytics/telemetry.dart';
import '../lib/analytics/personal_pattern.dart';

void check(bool pass, String message) {
  if (!pass) throw StateError(message);
}

void main() {
  telemetryChecks();
  const now = 30000000;
  List<Minute> series({int days = 14, int minutes = 10, double today = 70}) => [
    for (var day = 0; day <= days; day++)
      for (var m = 1; m <= minutes; m++)
        (
          epochMinute: now - 1440 * day - m,
          bpm: day == 0 ? today : 70.0,
          oxygen: 98.0,
        ),
  ];
  PersonalPattern run(List<Minute> rows) => PersonalPattern.fit(rows, now);
  check(run([]).novelty == null, 'empty');
  check(run(series(days: 13)).novelty == null, 'cold start');
  check(run(series(minutes: 9)).novelty == null, 'sparse');
  check(run(series()).novelty == 0, 'ties');
  check(
    run(
          series(today: 100)
              .map<Minute>(
                (m) => (epochMinute: m.epochMinute, bpm: m.bpm, oxygen: null),
              )
              .toList(),
        ).novelty ==
        1,
    "pulse-only",
  );
  final unusual = run(series(today: 100));
  check(
    unusual.novelty == 1 &&
        unusual.baseline!.bpm == 70 &&
        unusual.current!.bpm == 100,
    'novelty',
  );
  final rows = series(minutes: 15);
  rows.removeRange(0, 3);
  check(run(rows).stale && run(rows).novelty == null, 'stale');
  check(
    run([...series(minutes: 9), ...series(minutes: 9)]).minutes == 9,
    'duplicates',
  );
  check(run(series(days: 30)).referenceDays == 28, 'bounded history');
  for (final bad in <double?>[double.nan, double.infinity, null, 0, 251]) {
    check(
      run([
            ...series(minutes: 9),
            (epochMinute: now - 10, bpm: bad, oxygen: 99.0),
          ]).minutes ==
          9,
      'invalid input',
    );
  }
  for (final t in [-1, 0, 31, 1439]) {
    check(
      run([
            ...series(minutes: 9),
            (epochMinute: now - t, bpm: 80.0, oxygen: 99.0),
          ]).minutes ==
          9,
      'outside window',
    );
  }
  check(
    run([...series(), (epochMinute: now - 11, bpm: 240.0, oxygen: 11.0)])
            .novelty ==
        0,
    'isolated spike',
  );
  print('Personal pattern checks passed');
}

void telemetryChecks() {
  check(crc16('123456789'.codeUnits) == 0x4b37, 'CRC standard vector');
  final id = List.generate(8, (i) => i);
  final decoder = TelemetryDecoder(id);
  Uint8List frame(int seq, {int flags = 1, int quality = 90}) {
    final b = Uint8List(34)
      ..[0] = 1
      ..setRange(1, 9, id)
      ..[31] = quality;
    ByteData.sublistView(b)
      ..setUint32(9, seq, Endian.little)
      ..setUint16(21, flags, Endian.little)
      ..setUint16(23, 723, Endian.little)
      ..setUint16(25, 980, Endian.little)
      ..setUint16(27, 3251, Endian.little)
      ..setUint16(32, crc16(b.take(32)), Endian.little);
    return b;
  }

  check(
    decoder.decode(frame(0xffffffff)) ==
        (heartRate: 72, oxygen: 98, boardC: 32.51),
    'wire',
  );
  check(decoder.decode(frame(0)) != null, 'wrap');
  check(decoder.decode(frame(0)) == null, 'duplicate');
  check(decoder.decode(frame(0xffffffff)) == null, 'old packet');
  check(decoder.decode(frame(1, flags: 3))?.heartRate == null, 'motion');
  check(decoder.decode(frame(2, quality: 30))?.oxygen == null, 'quality');
  check(decoder.decode(frame(3)..[2] = 55) == null, 'corrupt frame');
  check(
    TelemetryDecoder(List.filled(8, 9)).decode(frame(3)) == null,
    'foreign device',
  );
  check(decoder.decode([1]) == null, 'short packet');
  print('Telemetry checks passed');
}
