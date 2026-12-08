# 10 — Dynamic Mission Graph

## Purpose

The DMG represents response objectives and their dependencies as a graph that can be reviewed and updated as incident evidence changes. It is a decision-support plan, not an autonomous command authority.

## Graph model

- **Mission node:** Objective, type, status, priority, owner/assignee, required capability, estimated duration, location, approval state, and evidence links.
- **Dependency edge:** `requires`, `blocks`, `follows`, `informs`, or `resource-conflict`; includes rationale and validity.
- **Constraint:** Hazard, access, route, time window, resource, jurisdiction, or approval constraint.
- **Resource:** Team or asset with capability, availability, location, capacity, and freshness.
- **Version:** Graph version, BSM version, map revision, policy version, algorithm version, and creation event.

## Lifecycle

`draft → proposed → awaiting_approval → approved → dispatched → acknowledged → active → completed` with alternate `held`, `blocked`, `cancelled`, and `failed` states. Transitions are validated and recorded. A changed critical constraint may move an active or proposed node to `blocked` or `held`; it cannot silently erase prior approval. Reapproval is required if mission intent, route, team, or critical evidence changed after approval.

## Replanning behavior

1. Receive committed BSM/resource delta.
2. Find graph nodes whose evidence or constraints reference changed entities.
3. Traverse dependency descendants and identify resource conflicts.
4. Mark affected recommendations invalid pending recomputation.
5. Re-evaluate feasibility, route, ordering, resource allocation, and dependency acyclicity.
6. Publish an atomic graph version with change summary and reasons.
7. Notify operators of newly blocked, changed, or approval-required nodes.

## Assignment and conflict rules

Assignments require capability match, current availability, valid location, and no incompatible exclusive assignment. Priority tie-breaking is configured and deterministic; the UI shows why a team was selected and alternatives. Resource shortage produces an explicit unresolved state rather than over-allocation. Commander decisions may override recommendations with required reason and audit event, subject to role policy.

## Graph invariants

- No dispatched mission references a superseded graph/BSM version without validated recheck.
- Required dependencies are satisfied or explicitly waived by authorized policy/actor.
- The committed prerequisite graph is acyclic.
- Mission IDs remain stable when intent is unchanged; revisions are explicit.
- Every change has triggering evidence and algorithm/policy version.
- No proposal is described as a guarantee of safety or outcome.

## Presentation

Command Center shows prioritized actionable missions and dependencies without requiring a graph-theory view. Selecting a mission highlights its floor/zone/route, prerequisites, evidence, uncertainty, and approval status. Black Box provides full graph-version history and replay.
