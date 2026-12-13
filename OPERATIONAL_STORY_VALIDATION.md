# FireVision — Operational Story Validation (Phase 9.6.12)

**Objective:** Verify that an operator pressing **PLAY** observes a complete, self-explanatory emergency narrative from normal factory operations through recovery (`Tick 0` → `Tick 39`).

| Tick Window | Operational Beat | Verified UI & 3D State |
| --- | --- | --- |
| `0–1` | **Normal Factory Operations** | `NORMAL FACTORY OPERATIONS` banner; 10 staff + 4 AGVs operating on schedule; `1480+ units`, `~1440 kW`. |
| `2–10` | **Multi-Stage Fire Detection** | `THM-201` → `SMK-201` → `GAS-201` → `CrossValidation` → `FalseAlarmVerification` → `FireConfirmed` (`97% AI`). |
| `11–13` | **Alarm, Emergency Mode & E-Stop** | `EMERGENCY MODE ACTIVE` banner; robotic arms & AGVs halt (`E-Stop`); sprinklers & `+35 Pa` stairwell pressurization engage. |
| `14–25` | **QNX Takeover, Multi-Agent Dispatch & Evacuation** | `QnxAuthoritative` banner; `RECON-BOT-01` scouts Lab 201; `POLICE-PERIM-01` & `EMS-MEDIC-01` stage; workers reach Muster Zone A (`10/10`). |
| `26–33` | **Sensor Faults, Replanning & Victim Extraction** | `GAS-201` degraded / `SMK-301` conflict bypassed via AI Decision Trace; `E1-LEAD` retreats cleanly; `Occupant-01` extracted to South Triage Bay (`Evacuated`). |
| `34–39` | **Cooling, Inspection & Recovery (`100%`)** | Fire HRR & heat cells cool by `88%`; `Occupant-01` reaches `HospitalTransfer`; `Recovery: Machine Restart & Worker Return (100%)`. |

**Validation Result:** Passed live Playwright E2E inspection (`baselineBanner: true`, `emergencyBanner: true`, `aiTraceVisible: true`, `commChannelsVisible: true`, `rescueVisible: true`, `recoveryVisible: true`, `replayLockedText: "Replay Locked (Read-Only)"`).
