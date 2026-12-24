# Roadmap to Solis 2.0

| Version | Goal | Status |
| --- | --- | --- |
| 1.0 | Stable native installed launcher | Original 2DS build tested by project owner |
| 1.0.1 | Upright camera and direct first Home frame | Source changes complete |
| 1.1 | Artwork-first library, camera quality options, sharper Cinema, organized settings | Source changes complete; hardware validation pending |
| 1.x | Polish camera stability, video throughput, artwork workflows, native launch and resume behavior | Planned |
| 2.0 | Optional automatic startup into Solis and direct return to Solis after closing games | Research, integration and recovery testing required |

2.0 should remain reversible and retain the standard HOME Menu and existing
system settings/protections as a recovery route. Do not overwrite system
titles, NAND or firmware to test 1.1. An ordinary user CIA cannot guarantee
control of boot or HOME lifecycle, and a game normally returns to Nintendo
HOME Menu. 2.0 needs separately validated native integration and tests across
launch, close, sleep, errors and recovery paths, including original models
and New models. No firmware patch, boot configuration change or return hook
is provided in 1.1.
