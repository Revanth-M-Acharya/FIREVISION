# 13 — UI/UX Specification

## Design objective

Present a calm, dense, professional command interface. Include information that changes understanding or action. Matte palette: background #0B0F14, panel #12171F, secondary #1B222C, primary #1976D2, danger #E53935, warning #FFB300, success #43A047, text #F5F5F5, muted #A9B2BD. Status uses text and shape as well as color. Use Inter or IBM Plex Sans and Lucide icons with clear labels.

## Global shell

Persistent top bar contains product/environment, site/building, incident ID/status, feed freshness/degradation, current user/role, and three routes: Command Center, Black Box, Guide. Demo mode is conspicuously labeled.

## Page 1 — Command Center

The primary workspace gives more than half the desktop viewport to two synchronized panels and a compact mission/timeline rail. The lower support area contains building state, prioritized mission queue, team status, and event feed. Critical alerts and approval actions stay discoverable.

### 3D exploded building

Show the complete building as separated, aligned floor plates in an isometric view. Floors remain individually visible and clickable. Slow rotation is optional and near-static by default; provide pause/reset and an accessible floor list. Selection highlights one floor without hiding others.

### Synchronized 2D tactical floor

Show the selected floor plan in top view beside the 3D building. Selecting a floor in either view selects it in both. Show rooms/zones, doors, stairs, exits, routes, teams, sensors, and affected zones as layers. Fit-to-floor is default; provide zoom, pan, and reset. Smoke and heat overlays are translucent and preserve visible geometry, labels, routes, and exits. Selection details show confidence, freshness, source, and simulated status.

### Missions and supporting panels

Mission list shows priority, location, assignee, prerequisites, approval state, and reason. Selecting a mission highlights its route and affected zone in both views. Approve/hold/modify/cancel controls show impact; consequential actions require confirmation and overrides require a reason. Building state shows alarms, feed age, affected floors, and unknown/conflicting inputs. Team status shows assignment, location age, capability, and acknowledgement. Event feed links to Black Box detail.

## Page 2 — Black Box

Read-only incident record and replay. Provide search, filters, event detail, source/provenance, BSM and graph versions, rationale, approval/override history, dispatch/acknowledgement states, and synchronized replay. Replay cannot issue commands. Exports include timezone, filters, integrity metadata, and authorization.

## Page 3 — Guide

Explain product boundary and simulator role, event flow, QNX MOC, BSM, DMG, risk and route reasoning, human approval, uncertainty labels, and navigation. Use concise diagrams and a sample incident labeled simulated.

## Interaction and accessibility

Animate only functional transitions: floor selection, route/state change, and replay. Respect reduced motion. Provide keyboard navigation, visible focus, screen-reader names, scalable text, sufficient contrast, and non-color status signals. Alarm acknowledgement does not clear the underlying condition. Define loading, empty, stale, conflict, degraded, disconnected, permission-denied, and error states. At narrow widths stack views while preserving synchronization and critical status.

## Recommended implementation packages

For React, consider React Three Fiber/Three.js for the 3D floor stack, Drei only for needed helpers, React Flow only if direct graph interaction is needed, TanStack Query for server state, Zustand for local view selection, Lucide React, and accessible Radix UI primitives where useful. Pin versions and review maintenance, licensing, accessibility, and bundle size before installation. These are recommendations, not a requirement to install every package.

## Acceptance

Verify synchronized floor/mission selection, visible geometry under overlays, correct legends/timestamps, demo labeling, stale/conflicting state comprehension, keyboard and screen-reader flows, role-restricted controls, and replay read-only behavior. Conduct operator usability evaluation before field use.
