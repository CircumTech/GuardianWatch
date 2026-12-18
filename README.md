# Guardian Watch

An Android and iOS Flutter client, an ESP32-C3 engineering prototype and a FastAPI service for reviewing personal pulse trends. This branch is for development and unpowered mechanical fit checks. There is no clinical performance claim or production release.

## Start here

| Area | Source | What to review |
| --- | --- | --- |
| Mobile | [Flutter app](guardianwatch/) | Sign in, pair from Dashboard, open Insights → My pattern |
| Algorithm | [Personal pattern](guardianwatch/lib/analytics/personal_pattern.dart) | Quality limits, reference population, rank and abstention |
| Device | [ESP-IDF](guardianwatch-firmware/) | Optical sampling, BLE proofs and packet generation |
| Server | [FastAPI](guardianwatch-api/) | Scoped ingestion, duplicate uploads and history |
| Hardware | [Rev05 fit study](hardware/Rev05/README.md) | FreeCAD assembly, KiCad and unpowered fit checks |
| Verification | [Engineering guide](MOBILE_REVIEW.md) | Test commands, setup, limitations and release gates |

The ESP-IDF target expects a different sensor and board configuration from the Rev05 mechanical study. Do not flash that target to Rev05. Keep human ECG connections disabled.
