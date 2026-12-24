# Solis 1.1.0 Installed Launcher feature status

Source implemented means C++ implementation exists; it does not mean hardware
verification. Host tests exercise portable logic and selected source ordering.

| Area | Status |
|---|---|
| Responsive startup | Background preferences/boot log, separate PTM battery job, System font cold launch; mock job tests; physical timing pending |
| Full-art game screen, larger icon grid, light/dark, accents, Settings > Quick controls | Implemented; host geometry checks and layout preview |
| Installed titles, local 3DSX, snapshots, partial results | Implemented; host catalog/worker mock tests; physical launch pending |
| Favourites, recents and search | Implemented; local metadata; recents record requested launches, not guaranteed game starts |
| Installable CIA | Build target, original banner, SD user-title profile and structural validation implemented; native package and device tests pending |
| Native title handoff | Verified titles, confirm twice, cleanup then standard APT chainloader; device test required |
| Raw 3DSX handoff | Only in compatible HBL context; installed CIA displays HBL fallback |
| Physical slider sync and manual media trim | Implemented; live position read, native output gain left at unity; host logic/mock tests pass; device validation pending |
| Six 3DS-family models | Standard 2D screen setup and model-aware About/Diagnostics; native model-by-model testing pending |
| MP3, PCM WAV | Implemented; portable MP3 tests; DSP behavior pending |
| Prepared MJPEG MP4 and UVM | Sharp 400×224 and Fast 256×144 MJPEG/PCM profiles; native decoding/seek performance requires testing |
| Last prepared-MP4 resume, opt-out and restart | Implemented; portable bookmark tests; physical playback pending |
| Front/rear camera, JPEG, timer, grid | Implemented with VGA 640×480 preference, QVGA alternate, two receive buffers and bounded recovery; host mock/pixel/touch tests; hardware pending |
| Photo gallery | Implemented for JPEG and UIM; device test required |
| File manager / backups | Implemented managed local copies and read-only export, not restore |
| Retro integration / offline store | Implemented local discovery and compatible handoff; no ROMs or remote downloads |
| Automatic battery percentage and brightness | MCU/PTM background sampling, estimate clearly marked; actual readings pending device validation |
| Wi-Fi app | Read status/SSID and request connection to saved networks using AC; new profiles use official Internet Settings; host mock tests |
| Touch-only dock, L/R game paging | Implemented, with tested hitboxes; physical validation pending |
| Power confirmation | Confirm-first shutdown request after clean exit; fallback to native POWER menu; physical button handled by firmware; device test required |
| Automatic native video recording / 720p H.264 / 5 GHz | Not included; original 2DS limitations |
| Replacing HOME Menu / automatic boot / firmware | Planned for 2.0; not included in 1.1 |

The previous detailed user guide is retained in docs/previous-release-guide.md.
