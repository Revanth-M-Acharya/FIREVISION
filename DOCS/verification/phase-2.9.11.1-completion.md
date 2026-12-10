# Phase 2.9.11.1 Verification — Native Momentics Project Verification

**Branch:** `phase-2.9.11.1/native-momentics-verification`  
**Scope:** Audit & repair of `.project`, `.cproject`, and `.settings/` for native Eclipse CDT / QNX Momentics SDP 8.0 compatibility.

## 1. Audited & Repaired Metadata

| Subsystem | Inspected Component | Audit & Repair Outcome |
|---|---|---|
| **QNX & CDT Natures** | [`.project`](../../.project) | Verified `cnature`, `ccnature`, `managedBuildNature`, `ScannerConfigNature`, and `com.qnx.tools.ide.qde.core.qnxnature`. |
| **Builders** | [`.project`](../../.project), [`.cproject`](../../.cproject) | Verified `genmakebuilder` (`clean,full,incremental,`), `ScannerConfigBuilder`, external `cmake -DPRESET=... -P momentics-build.cmake` invocation, `useDefaultBuildCmd="false"`, and `keepEnvironmentInBuild="true"`. |
| **Scanner & Language Settings** | [`.cproject`](../../.cproject), [`.settings/language.settings.xml`](../../.settings/language.settings.xml) | Repaired `<tool superClass>` from invalid `settings.holder.g++` to canonical `org.eclipse.cdt.build.core.settings.holder`; added `languageId`, `languageName`, and `sourceContentType` on `<inputType>` for both C++ and C; widened `GCCBuildCommandParser` regex to match full QNX compiler paths `(.*qcc)\|(.\*q\+\+)`. |
| **Binary Parsers** | [`.cproject`](../../.cproject) | Added `org.eclipse.cdt.core.GNU_ELF` alongside `org.eclipse.cdt.core.ELF` across all QNX configurations (plus `MachO64` on host check) for 64-bit `aarch64le`/`x86_64` symbol extraction. |
| **Error Parsers** | [`.cproject`](../../.cproject) | Added `org.eclipse.cdt.core.GASErrorParser` into `<configuration errorParsers="...">` to match `<extensions>` 1:1. |
| **Include Discovery & Indexer** | [`.cproject`](../../.cproject), [`.settings/org.eclipse.cdt.core.prefs`](../../.settings/org.eclipse.cdt.core.prefs) | Verified all `23` repo `include/` paths (`shared/*`, `qnx/*`) plus `${env_var:QNX_TARGET}/usr/include` and `/usr/include/c++/v1`; enabled `fastIndexer`, `indexAllFiles`, `indexAllHeaderVersions`, `indexOnOpen`, and `useHeuristicIncludeResolution`. |

## 2. Verification & Open Gate

- XML syntax, Eclipse nature/builder/scanner/parser assertions, launch validation, canonical CMake preset bridge, and `./tools/verify-phase0.sh` (`29/29` CTest) verified cleanly.
- Live QNX Momentics IDE GUI (`qde`) and `qnx-sdp8-aarch64` / `qnx-sdp8-x86_64` compilation remain open until executed on a host with QNX SDP 8.0 installed.
