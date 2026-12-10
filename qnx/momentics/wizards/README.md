# FireVision Momentics Scaffolding Wizards (`qnx/momentics/wizards/`)

Use [`firevision_wizard.py`](firevision_wizard.py) from CLI or via the Momentics External Tools launchers (`Wizard_New_*.launch`) to scaffold new targets following exact FireVision CMake, header-guard, `.cproject` include, and documentation conventions:

| Wizard Kind | Command | Registered Targets & Files |
|---|---|---|
| **New Service** | `python3 qnx/momentics/wizards/firevision_wizard.py service <name>` | `qnx/<kebab>/` (`ManagedService` + `main.cpp` + `CMakeLists.txt`), root `CMakeLists.txt`, `.cproject` include, `.launch`, `DOCS/architecture/service-<kebab>.md` |
| **New IPC** | `python3 qnx/momentics/wizards/firevision_wizard.py ipc <name>` | `shared/ipc/include/firevision/ipc/<snake>_ipc.hpp` + `src/<snake>_ipc.cpp`, `shared/ipc/CMakeLists.txt`, `DOCS/architecture/ipc-<kebab>.md` |
| **New Module** | `python3 qnx/momentics/wizards/firevision_wizard.py module <name>` | `qnx/<kebab>/` (`firevision_<snake>_module`), root `CMakeLists.txt`, `.cproject` include, `DOCS/architecture/module-<kebab>.md` |
| **New Test** | `python3 qnx/momentics/wizards/firevision_wizard.py test <name>` | `tests/unit/<name>_test.cpp` (`FV_ASSERT`), `tests/unit/CMakeLists.txt` (`add_executable` + `add_test`), `DOCS/verification/<kebab>-test-spec.md` |
| **New Library** | `python3 qnx/momentics/wizards/firevision_wizard.py library <name>` | `shared/<snake>/` (`firevision_<snake>`), root `CMakeLists.txt`, `.cproject` include, `DOCS/architecture/library-<kebab>.md` |
