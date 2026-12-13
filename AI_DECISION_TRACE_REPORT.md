# FireVision — AI Decision Trace Report (Phase 9.6.12)

**Engine:** `frontend/src/simulation/AiDecisionExplainEngine.ts` + `frontend/src/simulation/CommunicationNetworkEngine.ts`

## Verified Explainable AI Decisions
1. **Tick 10 — Lab 201 North Portal Blocked → Stair-B Route Selected**
   - **Confidence:** `96%` | **Time Savings:** `-38s` | **Risk Reduction:** `-76%` (`94%` → `18%` risk)
   - **Units Redirected:** `E1-RESCUE`, `E1-LEAD`
2. **Tick 18 — Zone-1 Damper Isolation & Roof Exhaust Rebalance**
   - **Confidence:** `91%` | **Time Savings:** `-24s` | **Risk Reduction:** `-34%` (`60%` → `26%` risk)
   - **Units Redirected:** `HVAC-M`, `L2-VENT`
3. **Tick 26 — GAS-201 Fault Bypass → RECON-BOT-01 Threshold Hold**
   - **Confidence:** `89%` | **Time Savings:** `-15s` | **Risk Reduction:** `-42%` (`64%` → `22%` risk)
   - **Units Redirected:** `RECON-BOT-01`
4. **Tick 31 — SMK-301 Conflict → Optical Cross-Check & L2-VENT Replan**
   - **Confidence:** `93%` | **Time Savings:** `-18s` | **Risk Reduction:** `-29%` (`50%` → `21%` risk)
   - **Units Redirected:** `L2-VENT`

All advisories preserve `advisoryOnly: true` human confirmation requirements and read-only replay lockouts.
