import 'dart:typed_data';

import '../config/constants.dart';

int crc16(Iterable<int> bytes) {
  var crc = 0xffff;
  for (final byte in bytes) {
    crc ^= byte;
    for (var bit = 0; bit < 8; bit++) {
      crc = (crc >> 1) ^ ((crc & 1) == 1 ? 0xa001 : 0);
    }
  }
  return crc;
}

typedef Vitals = ({int? heartRate, int? oxygen, double? boardC});

/// One decoder per authenticated connection. Uptime is not a UTC timestamp.
class TelemetryDecoder {
  final List<int> _device;
  int? _sequence;
  TelemetryDecoder(List<int> device) : _device = List.unmodifiable(device) {
    if (device.length != 8) throw ArgumentError('Expected 8-byte watch ID');
  }
  Vitals? decode(List<int> bytes) {
    if (bytes.length != TelemetryPacket.totalBytes || bytes.first != 1)
      return null;
    final d = ByteData.sublistView(Uint8List.fromList(bytes));
    int u16(int i) => d.getUint16(i, Endian.little);
    if (crc16(bytes.take(32)) != u16(32)) return null;
    for (var i = 0; i < 8; i++) {
      if (bytes[i + 1] != _device[i]) return null;
    }
    final next = d.getUint32(9, Endian.little);
    if (_sequence != null) {
      final delta = (next - _sequence!) & 0xffffffff;
      if (delta == 0 || delta >= 0x80000000) return null;
    }
    _sequence = next;
    final good =
        u16(21) == 1 &&
        bytes[31] >= BleConstants.ppgQualityMinScore &&
        bytes[31] <= 100;
    final h = u16(23), o = u16(25), t = u16(27);
    return (
      heartRate: good && h >= 200 && h <= 2400 ? (h / 10).round() : null,
      oxygen: good && o >= 500 && o <= 1000 ? (o / 10).round() : null,
      boardC: t > 0 && t <= 6000 ? t / 100 : null,
    );
  }
}
