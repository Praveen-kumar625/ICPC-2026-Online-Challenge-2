# CF 2291A judge protocol — v90 submission 401542241 (889.438, counting best), pasted by Praveen 11 Dec 2026 00:49 IST

| Test | Points | Time ms | Mem MB |
|---|---|---|---|
| 1 | 46.8481 | 3000 | 24 |
| 2 | 42.6447 | 4312 | 25 |
| 3 | 33.7574 | 4093 | 26 |
| 4 | 32.0039 | 4765 | 24 |
| 5 | 29.4389 | 3750 | 26 |
| 6 | 36.8989 | 4468 | 26 |
| 7 | 32.1092 | 3656 | 47 |
| 8 | 39.4388 | 4500 | 48 |
| 9 | 28.8733 | 4609 | 49 |
| 10 | 35.0956 | 3968 | 26 |
| 11 | 46.2057 | 4265 | 48 |
| 12 | 27.2067 | 4437 | 26 |
| 13 | 25.2501 | 3437 | 26 |
| 14 | 45.4860 | 4796 | 25 |
| 15 | 42.8615 | 3828 | 26 |
| 16 | 35.7313 | 4546 | 47 |
| 17 | 32.4422 | 4796 | 25 |
| 18 | 29.4985 | 3546 | 27 |
| 19 | 39.6356 | 4453 | 24 |
| 20 | 29.2809 | 296 | 41 |
| 21 | 40.7035 | 3734 | 49 |
| 22 | 29.1822 | 3781 | 25 |
| 23 | 34.1149 | 4281 | 26 |
| 24 | 47.3089 | 4187 | 47 |
| 25 | 27.4214 | 4546 | 26 |

Total 889.438.

## CRITICAL observation — unused time budget
v90 finishes most tests far below the ~4.9s ceiling: #1 3000ms, #13 3437, #18 3546, #7 3656, #21 3734, #5 3750, #22 3781, #15 3828, #10 3968, #3 4093. Weak tests with >1s unused: #13 (25.25, 1.46s unused), #18 (29.50, 1.35s), #22 (29.18, 1.12s), #5 (29.44, 1.15s). Leaders' 910+ runs use 4625-4890ms on EVERY test. Our schedule ends early — likely schedule-driven exit, not proof (except #20 at 296ms = proven optimal). Full-budget utilisation (restart/ILS cycles until 4.85s on every test) is priority #1: even +2% on the 10 under-used tests ≈ +7-9 points.

v96 protocol (888.085) in cf2291_protocol_v96.md uses more time per test (most 4.1-4.9s) yet scores less — v90's per-second quality is higher; combining v90 quality with full-budget use is the target.
