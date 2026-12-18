import 'dart:async';

import 'package:flutter/material.dart';
import 'package:provider/provider.dart';

import '../../../analytics/personal_pattern.dart';
import '../../../providers/ble_provider.dart';
import '../../../services/local_db_service.dart';
import '../../../services/cloud_consent.dart';

class PatternView extends StatefulWidget {
  const PatternView({super.key});
  @override
  State<PatternView> createState() => _PatternViewState();
}

class _PatternViewState extends State<PatternView> {
  late Future<PersonalPattern?> result;
  bool? sync;
  bool saving = false;
  Timer? timer;
  final uid = CloudConsent.account;
  @override
  void initState() {
    super.initState();
    result = _read();
    CloudConsent.allows(uid).then((value) {
      if (mounted) setState(() => sync = value);
    }, onError: (Object _) {});
    timer = Timer.periodic(const Duration(minutes: 1), (_) {
      if (mounted &&
          TickerMode.of(context) &&
          ModalRoute.of(context)?.isCurrent == true)
        _refresh();
    });
  }

  @override
  void dispose() {
    timer?.cancel();
    super.dispose();
  }

  Future<void> _refresh() async {
    setState(() => result = _read());
    try {
      await result;
    } catch (_) {
      /* FutureBuilder renders the error. */
    }
  }

  Future<PersonalPattern?> _read() async {
    final id = context.read<BleProvider>().lastConnectedDeviceId;
    if (uid == null || id == null || uid != CloudConsent.account) return null;
    final db = await LocalDbService().db;
    final now = DateTime.now().millisecondsSinceEpoch ~/ 60000;
    String stamp(int minute) => DateTime.fromMillisecondsSinceEpoch(
      minute * 60000,
      isUtc: true,
    ).toIso8601String();
    final minutes = <Minute>[];
    // Indexed time ranges avoid scanning weeks of ECG or raw telemetry.
    for (var day = 0; day <= PersonalPattern.horizon; day++) {
      if (!mounted || uid != CloudConsent.account) return null;
      final end = now - day * 1440;
      final rows = await db.rawQuery(
        """
    SELECT substr(recorded_at,1,16) AS minute,
      avg(CASE WHEN heart_rate BETWEEN 20 AND 240 THEN heart_rate END) AS h,
      avg(CASE WHEN spo2 BETWEEN 50 AND 100 THEN spo2 END) AS o
    FROM health_records WHERE user_id=? AND device_id=?
      AND recorded_at>=? AND recorded_at<? AND recorded_at LIKE '%Z'
    GROUP BY minute
   """,
        [uid, id, stamp(end - PersonalPattern.window), stamp(end)],
      );
      for (final row in rows) {
        final t = DateTime.tryParse("${row['minute']}:00Z");
        if (t != null)
          minutes.add((
            epochMinute: t.millisecondsSinceEpoch ~/ 60000,
            bpm: (row['h'] as num?)?.toDouble(),
            oxygen: (row['o'] as num?)?.toDouble(),
          ));
      }
    }
    if (!mounted ||
        uid != CloudConsent.account ||
        id != context.read<BleProvider>().lastConnectedDeviceId)
      return null;
    return PersonalPattern.fit(minutes, now);
  }

  Future<void> _toggle(bool value) async {
    if (uid == null || saving) return;
    setState(() => saving = true);
    try {
      await CloudConsent.set(uid!, value);
      if (mounted) setState(() => sync = value);
    } catch (_) {
      if (mounted)
        ScaffoldMessenger.of(context).showSnackBar(
          const SnackBar(content: Text('Could not change sync. Try again.')),
        );
    } finally {
      if (mounted) setState(() => saving = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final theme = Theme.of(context);
    final colors = theme.colorScheme;
    return RefreshIndicator(
      onRefresh: _refresh,
      child: ListView(
        physics: const AlwaysScrollableScrollPhysics(),
        padding: const EdgeInsets.all(16),
        children: [
          FutureBuilder<PersonalPattern?>(
            future: result,
            builder: (context, snap) {
              if (snap.hasError)
                return ListTile(
                  title: const Text('Local history unavailable'),
                  trailing: TextButton(
                    onPressed: _refresh,
                    child: const Text('Retry'),
                  ),
                );
              final p = snap.data;
              if (p == null)
                return snap.connectionState == ConnectionState.waiting
                    ? const LinearProgressIndicator()
                    : const Card(
                        child: Padding(
                          padding: EdgeInsets.all(20),
                          child: Text(
                            'Connect a watch to start learning your personal pattern.',
                          ),
                        ),
                      );
              final rank = p.novelty;
              final current = p.current;
              final base = p.baseline;
              return Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Card(
                    color: colors.primaryContainer,
                    child: Padding(
                      padding: const EdgeInsets.all(20),
                      child: DefaultTextStyle.merge(
                        style: TextStyle(color: colors.onPrimaryContainer),
                        child: Column(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            const Text(
                              'PERSONAL PATTERN   /   LAST 30 MINUTES',
                            ),
                            const SizedBox(height: 12),
                            Text(
                              rank == null
                                  ? (p.stale
                                        ? 'Waiting for fresh data'
                                        : current == null
                                        ? 'Collecting readings'
                                        : 'Learning your baseline')
                                  : '${(100 * rank).round()}% novelty rank',
                              style: theme.textTheme.headlineSmall?.copyWith(
                                color: colors.onPrimaryContainer,
                                fontWeight: FontWeight.bold,
                              ),
                            ),
                            const SizedBox(height: 12),
                            Text(
                              rank == null
                                  ? 'Requires 10 heart rate minutes including a reading in the last 3 complete minutes, and 14 comparable days.'
                                  : 'Your recent readings were more isolated than ${(rank * p.referenceDays).round()} of ${p.referenceDays} past windows. This describes difference only. It does not measure health risk.',
                            ),
                            const SizedBox(height: 16),
                            LinearProgressIndicator(
                              value: (p.referenceDays / 14)
                                  .clamp(0.0, 1.0)
                                  .toDouble(),
                              borderRadius: BorderRadius.circular(6),
                              minHeight: 7,
                            ),
                            const SizedBox(height: 8),
                            Text(
                              '${p.minutes} heart rate minutes  ·  ${p.referenceDays} reference days',
                            ),
                          ],
                        ),
                      ),
                    ),
                  ),
                  for (final item in [
                    ('Heart rate', 'bpm', current?.bpm, base?.bpm),
                    if (current?.oxygen != null && base?.oxygen != null)
                      ('Oxygen estimate', '%', current?.oxygen, base?.oxygen),
                  ])
                    Card(
                      child: ListTile(
                        title: Text(item.$1),
                        subtitle: Text(
                          'Typical   ${item.$4?.toStringAsFixed(1) ?? '—'} ${item.$2}',
                        ),
                        trailing: Text(
                          '${item.$3?.toStringAsFixed(1) ?? '—'} ${item.$2}',
                          style: theme.textTheme.titleMedium,
                        ),
                      ),
                    ),
                ],
              );
            },
          ),
          const ExpansionTile(
            title: Text('How the comparison works'),
            children: [
              Padding(
                padding: EdgeInsets.all(16),
                child: Text(
                  'Your phone averages each minute and compares median heart rate (plus oxygen only with complete coverage) with matching half-hours over the previous 28 days at the same UTC time. A nearest-neighbor model measures distance to the three most similar windows. Motion, activity, fit and sensor errors can change the rank. The watch cannot confirm a medical condition.',
                ),
              ),
            ],
          ),
          SwitchListTile(
            title: const Text('Sync readings and insights'),
            subtitle: const Text(
              'Optional. Includes previously queued readings for this account. Turning sync off keeps past uploads and cannot recall requests already sent.',
            ),
            value: sync ?? false,
            onChanged: saving || sync == null || uid == null ? null : _toggle,
          ),
          TextButton.icon(
            onPressed: _refresh,
            icon: const Icon(Icons.refresh),
            label: const Text('Refresh local pattern'),
          ),
        ],
      ),
    );
  }
}
