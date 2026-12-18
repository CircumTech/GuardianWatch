import 'dart:math' as math;

typedef Minute = ({int epochMinute, double? bpm, double? oxygen});
typedef Point = ({double bpm, double? oxygen});

double _median(Iterable<double> values) {
  final sorted = values.toList()..sort();
  final middle = sorted.length ~/ 2;
  return (sorted[middle] + sorted[(sorted.length - 1) ~/ 2]) / 2;
}

Point _center(List<Point> points) => (
  bpm: _median(points.map((p) => p.bpm)),
  oxygen: points.every((p) => p.oxygen != null)
      ? _median(points.map((p) => p.oxygen!))
      : null,
);

/// Compare the trailing 30 complete minutes with equivalent UTC windows.
/// No diagnostic classes. No cross-user training. One vector per minute.
class PersonalPattern {
  final int minutes;
  final int referenceDays;
  final Point? current;
  final Point? baseline;
  final double? novelty;
  final bool stale;
  static const minDays = 14;
  static const minMinutes = 10;
  static const horizon = 28;
  static const window = 30;

  const PersonalPattern._(
    this.minutes,
    this.referenceDays,
    this.current,
    this.baseline,
    this.novelty,
    this.stale,
  );

  static PersonalPattern fit(Iterable<Minute> input, int nowMinute) {
    final windows = List.generate(horizon + 1, (_) => <int, Point>{});
    for (final row in input) {
      final age = nowMinute - row.epochMinute;
      if (age < 1 ||
          age > horizon * 1440 + window ||
          (age - 1) % 1440 >= window)
        continue;
      final h = row.bpm;
      final o = row.oxygen;
      if (h == null || !h.isFinite || h < 20 || h > 240) continue;
      windows[(age - 1) ~/ 1440][age] = (
        bpm: h,
        oxygen: o != null && o.isFinite && o >= 50 && o <= 100 ? o : null,
      );
    }
    final live = windows.first;
    final history = [
      for (final day in windows.skip(1))
        if (day.length >= minMinutes) _center(day.values.toList()),
    ];
    final stale = !live.keys.any((age) => age <= 3);
    final current = live.length < minMinutes || stale
        ? null
        : _center(live.values.toList());
    final baseline = history.length < minDays ? null : _center(history);
    if (current == null || baseline == null) {
      return PersonalPattern._(
        live.length,
        history.length,
        current,
        baseline,
        null,
        stale,
      );
    }

    // Symmetric leave-one-out kNN. Use robust scales with resolution floors.
    final all = [...history, current];
    final center = _center(all);
    final sh = math.max(
      1.0,
      1.4826 * _median(all.map((p) => (p.bpm - center.bpm).abs())),
    );
    // Use oxygen only if every window has complete usable coverage.
    final oxygen = center.oxygen;
    final so = oxygen == null
        ? 1.0
        : math.max(
            1.0,
            1.4826 * _median(all.map((p) => (p.oxygen! - oxygen).abs())),
          );
    double score(int i) {
      final distances = <double>[];
      for (var j = 0; j < all.length; j++) {
        if (j == i) continue;
        final h = (all[i].bpm - all[j].bpm) / sh;
        final o = oxygen == null ? 0.0 : (all[i].oxygen! - all[j].oxygen!) / so;
        distances.add(math.sqrt(h * h + o * o));
      }
      distances.sort();
      return (distances[0] + distances[1] + distances[2]) / 3;
    }

    final scores = List.generate(all.length, score);
    // Strict comparison counts ties conservatively.
    final rank = scores.where((s) => s < scores.last).length / history.length;
    return PersonalPattern._(
      live.length,
      history.length,
      current,
      baseline,
      rank,
      false,
    );
  }
}
