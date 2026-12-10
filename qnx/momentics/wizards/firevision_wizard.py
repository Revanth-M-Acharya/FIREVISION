#!/usr/bin/env python3
"""
FireVision QNX Momentics Code & Target Scaffolding Wizards.

Supports creating:
  service <name>   - New QNX ManagedService under qnx/<kebab-name>/ + Launch + CMake + Docs
  ipc <name>       - New bounded IPC message contract under shared/ipc/ + CMake + Docs
  library <name>   - New shared C++ library under shared/<snake_name>/ + CMake + .cproject + Docs
  module <name>    - New QNX C++ library module + unit test under qnx/<kebab-name>/ + CMake + Docs
  test <name>      - New unit test under tests/unit/<name>.cpp + tests/unit/CMakeLists.txt + Docs

Never hardcodes user paths; updates root/module CMakeLists.txt, .cproject include paths,
and documentation deterministically while keeping CMake as the canonical build system.
"""

import argparse
import pathlib
import re
import sys
import xml.sax.saxutils as sax


def normalize_names(raw: str):
    cleaned = re.sub(r"[^a-zA-Z0-9]+", "_", raw.strip()).strip("_").lower()
    if not cleaned or not cleaned[0].isalpha():
        raise ValueError(f"Invalid identifier '{raw}': must start with a letter.")
    parts = [p for p in cleaned.split("_") if p]
    snake = "_".join(parts)
    kebab = "-".join(parts)
    pascal = "".join(p.capitalize() for p in parts)
    upper = snake.upper()
    return snake, kebab, pascal, upper


def insert_before_marker_or_append(path: pathlib.Path, marker: str, snippet: str) -> None:
    text = path.read_text(encoding="utf-8")
    if snippet.strip() in text:
        return
    if marker in text:
        text = text.replace(marker, snippet + marker, 1)
    else:
        if not text.endswith("\n"):
            text += "\n"
        text += "\n" + snippet
    path.write_text(text, encoding="utf-8")


def register_cproject_include(root: pathlib.Path, rel_include: str) -> None:
    cproj = root / ".cproject"
    if not cproj.is_file():
        return
    val = f"${{workspace_loc:/FireVision}}/{rel_include}"
    entry = f'\t\t\t\t\t\t\t\t\t<listOptionValue builtIn="false" value="{val}"/>'
    text = cproj.read_text(encoding="utf-8")
    if val in text:
        return
    anchor = '\t\t\t\t\t\t\t\t\t<listOptionValue builtIn="false" value="${workspace_loc:/FireVision}/qnx/watchdog/include"/>'
    if anchor in text:
        text = text.replace(anchor, anchor + "\n" + entry)
        cproj.write_text(text, encoding="utf-8")


def write_new(path: pathlib.Path, content: str) -> None:
    if path.exists():
        raise FileExistsError(f"Target already exists: {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


def create_service(root: pathlib.Path, raw_name: str) -> None:
    snake, kebab, pascal, upper = normalize_names(raw_name)
    svc_dir = root / "qnx" / kebab
    lib_target = f"firevision_{snake}_service_lib"
    exe_target = f"{pascal}Service"

    write_new(
        svc_dir / "CMakeLists.txt",
        f"""add_library({lib_target} STATIC
    src/{snake}_service.cpp
)

target_include_directories({lib_target}
    PUBLIC
        "${{CMAKE_CURRENT_SOURCE_DIR}}/include"
)

target_link_libraries({lib_target}
    PUBLIC
        firevision_ipc
)

add_executable({exe_target}
    src/main.cpp
)

target_link_libraries({exe_target}
    PRIVATE
        {lib_target}
)
""",
    )

    write_new(
        svc_dir / "include/firevision/services" / f"{snake}_service.hpp",
        f"""#ifndef FIREVISION_QNX_{upper}_SERVICE_HPP
#define FIREVISION_QNX_{upper}_SERVICE_HPP

#include <cstdint>

#include "firevision/ipc/service_runner.hpp"

namespace firevision::services {{

/**
 * @brief Native QNX managed service scaffolded via Momentics Wizard.
 */
class {exe_target} final : public ipc::ManagedService {{
public:
    {exe_target}();

    [[nodiscard]] std::uint64_t ticks_processed() const noexcept;

protected:
    [[nodiscard]] core::Status on_configure(const config::ConfigStore& store) override;
    void on_tick() override;

private:
    std::uint64_t ticks_processed_{{0U}};
}};

}} // namespace firevision::services

#endif // FIREVISION_QNX_{upper}_SERVICE_HPP
""",
    )

    write_new(
        svc_dir / "src" / f"{snake}_service.cpp",
        f"""#include "firevision/services/{snake}_service.hpp"

namespace firevision::services {{

{exe_target}::{exe_target}() : ipc::ManagedService("{exe_target}", "{kebab}") {{}}

std::uint64_t {exe_target}::ticks_processed() const noexcept {{
    return ticks_processed_;
}}

core::Status {exe_target}::on_configure(const config::ConfigStore& /*store*/) {{
    ticks_processed_ = 0U;
    return core::Status::success();
}}

void {exe_target}::on_tick() {{
    ++ticks_processed_;
}}

}} // namespace firevision::services
""",
    )

    write_new(
        svc_dir / "src/main.cpp",
        f"""#include "firevision/services/{snake}_service.hpp"

int main(int argc, char* argv[]) {{
    firevision::services::{exe_target} service;
    return firevision::ipc::run_native_service_main(service, argc, argv);
}}
""",
    )

    write_new(
        svc_dir / "README.md",
        f"""# {exe_target} (`qnx/{kebab}/`)

Native QNX SDP 8.0 service target `{exe_target}` inheriting `firevision::ipc::ManagedService`.
""",
    )

    insert_before_marker_or_append(
        root / "CMakeLists.txt",
        "\nif(FIREVISION_BUILD_TESTS)",
        f"add_subdirectory(qnx/{kebab})\n",
    )
    register_cproject_include(root, f"qnx/{kebab}/include")

    inner_memento = (
        '<?xml version="1.0" encoding="UTF-8" standalone="no"?>\n'
        '<sourceLookupDirector>\n'
        '  <sourceContainers duplicates="false">\n'
        '    <container memento="&lt;?xml version=&quot;1.0&quot; encoding=&quot;UTF-8&quot; standalone=&quot;no&quot;?&gt;&#10;&lt;defaultProject/&gt;&#10;" typeId="org.eclipse.debug.core.containerType.default"/>\n'
        '  </sourceContainers>\n'
        '</sourceLookupDirector>\n'
    )
    escaped_memento = sax.escape(inner_memento, {'"': "&quot;"})
    launch_path = root / "qnx/momentics/launches" / f"{exe_target}_qnx_aarch64.launch"
    if not launch_path.exists():
        write_new(
            launch_path,
            f'''<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<launchConfiguration type="com.qnx.tools.ide.qde.launch.qnxApplicationType">
\t<stringAttribute key="org.eclipse.cdt.launch.PROJECT_ATTR" value="FireVision"/>
\t<stringAttribute key="org.eclipse.cdt.launch.PROGRAM_NAME" value="build/qnx-sdp8-aarch64/qnx/{kebab}/{exe_target}"/>
\t<stringAttribute key="org.eclipse.cdt.launch.DEBUGGER_START_MODE" value="run"/>
\t<booleanAttribute key="org.eclipse.cdt.launch.DEBUGGER_STOP_AT_MAIN" value="true"/>
\t<stringAttribute key="org.eclipse.cdt.launch.DEBUGGER_STOP_AT_MAIN_SYMBOL" value="main"/>
\t<stringAttribute key="org.eclipse.cdt.dsf.gdb.DEBUG_NAME" value="${{env_var:QNX_HOST}}/usr/bin/ntoaarch64-gdb"/>
\t<stringAttribute key="org.eclipse.cdt.dsf.gdb.GDB_INIT" value="${{workspace_loc:/FireVision}}/qnx/momentics/debug/qnx-gdbinit"/>
\t<booleanAttribute key="org.eclipse.cdt.dsf.gdb.AUTO_SOLIB" value="true"/>
\t<stringAttribute key="org.eclipse.debug.core.source_locator_id" value="org.eclipse.cdt.debug.core.sourceLocator"/>
\t<stringAttribute key="org.eclipse.debug.core.source_locator_memento" value="{escaped_memento}"/>
\t<stringAttribute key="com.qnx.tools.ide.qde.core.TARGET_NAME" value="default"/>
\t<stringAttribute key="org.eclipse.debug.core.ARGUMENTS" value="/tmp/firevision/development.conf"/>
\t<stringAttribute key="org.eclipse.cdt.launch.WORKING_DIRECTORY" value="/tmp/firevision"/>
\t<booleanAttribute key="com.qnx.tools.ide.qde.core.AUTO_UPLOAD" value="true"/>
\t<stringAttribute key="com.qnx.tools.ide.qde.core.UPLOAD_LOCATION" value="/tmp/firevision"/>
</launchConfiguration>
''',
        )

    write_new(
        root / "DOCS/architecture" / f"service-{kebab}.md",
        f"""# {exe_target} Architecture

- **Directory:** `qnx/{kebab}/`
- **Library Target:** `{lib_target}`
- **Executable Target:** `{exe_target}`
- **Launch Configuration:** `{exe_target}_qnx_aarch64.launch`
""",
    )
    print(f"PASS: Created QNX service '{exe_target}' at qnx/{kebab}/")


def create_ipc(root: pathlib.Path, raw_name: str) -> None:
    snake, kebab, pascal, upper = normalize_names(raw_name)
    hdr = root / "shared/ipc/include/firevision/ipc" / f"{snake}_ipc.hpp"
    src = root / "shared/ipc/src" / f"{snake}_ipc.cpp"

    write_new(
        hdr,
        f"""#ifndef FIREVISION_IPC_{upper}_IPC_HPP
#define FIREVISION_IPC_{upper}_IPC_HPP

#include <cstdint>

namespace firevision::ipc {{

inline constexpr std::uint32_t k{pascal}IpcVersion = 1U;

struct {pascal}IpcMessage final {{
    std::uint32_t version{{k{pascal}IpcVersion}};
    std::uint64_t sequence_id{{0U}};
    std::uint32_t status_code{{0U}};
}};

[[nodiscard]] bool validate_{snake}_ipc(const {pascal}IpcMessage& msg) noexcept;

}} // namespace firevision::ipc

#endif // FIREVISION_IPC_{upper}_IPC_HPP
""",
    )

    write_new(
        src,
        f"""#include "firevision/ipc/{snake}_ipc.hpp"

namespace firevision::ipc {{

bool validate_{snake}_ipc(const {pascal}IpcMessage& msg) noexcept {{
    return msg.version == k{pascal}IpcVersion && msg.sequence_id > 0U;
}}

}} // namespace firevision::ipc
""",
    )

    cm = root / "shared/ipc/CMakeLists.txt"
    text = cm.read_text(encoding="utf-8")
    src_entry = f"    src/{snake}_ipc.cpp\n"
    if src_entry not in text:
        text = text.replace("set(IPC_SOURCES\n", "set(IPC_SOURCES\n" + src_entry, 1)
        cm.write_text(text, encoding="utf-8")

    write_new(
        root / "DOCS/architecture" / f"ipc-{kebab}.md",
        f"""# {pascal} IPC Contract

- **Header:** `shared/ipc/include/firevision/ipc/{snake}_ipc.hpp`
- **Source:** `shared/ipc/src/{snake}_ipc.cpp`
- **Target:** `firevision_ipc`
""",
    )
    print(f"PASS: Created IPC contract '{pascal}IpcMessage' in shared/ipc/")


def create_library(root: pathlib.Path, raw_name: str) -> None:
    snake, kebab, pascal, upper = normalize_names(raw_name)
    lib_dir = root / "shared" / snake
    target = f"firevision_{snake}"

    write_new(
        lib_dir / "CMakeLists.txt",
        f"""add_library({target} STATIC
    src/{snake}.cpp
)

target_include_directories({target}
    PUBLIC
        "${{CMAKE_CURRENT_SOURCE_DIR}}/include"
)

target_link_libraries({target}
    PUBLIC
        firevision_compiler_options
        firevision_core
)
""",
    )

    write_new(
        lib_dir / "include/firevision" / snake / f"{snake}.hpp",
        f"""#ifndef FIREVISION_{upper}_{upper}_HPP
#define FIREVISION_{upper}_{upper}_HPP

#include <cstdint>

namespace firevision::{snake} {{

class {pascal}Component final {{
public:
    {pascal}Component() noexcept = default;
    ~{pascal}Component() = default;

    {pascal}Component(const {pascal}Component&) = delete;
    {pascal}Component& operator=(const {pascal}Component&) = delete;

    [[nodiscard]] std::uint64_t version() const noexcept;
}};

}} // namespace firevision::{snake}

#endif // FIREVISION_{upper}_{upper}_HPP
""",
    )

    write_new(
        lib_dir / "src" / f"{snake}.cpp",
        f"""#include "firevision/{snake}/{snake}.hpp"

namespace firevision::{snake} {{

std::uint64_t {pascal}Component::version() const noexcept {{
    return 1U;
}}

}} // namespace firevision::{snake}
""",
    )

    write_new(
        lib_dir / "README.md",
        f"""# `shared/{snake}/` (`{target}`)

Shared static C++ library target `{target}`.
""",
    )

    insert_before_marker_or_append(
        root / "CMakeLists.txt",
        "\n# Phase 1 independent native QNX services",
        f"add_subdirectory(shared/{snake})\n",
    )
    register_cproject_include(root, f"shared/{snake}/include")

    write_new(
        root / "DOCS/architecture" / f"library-{kebab}.md",
        f"""# {pascal} Shared Library

- **Directory:** `shared/{snake}/`
- **CMake Target:** `{target}`
""",
    )
    print(f"PASS: Created shared library '{target}' at shared/{snake}/")


def create_test(root: pathlib.Path, raw_name: str) -> None:
    snake, kebab, pascal, _ = normalize_names(raw_name)
    test_target = snake if snake.endswith("_test") else f"{snake}_test"
    cpp_path = root / "tests/unit" / f"{test_target}.cpp"

    write_new(
        cpp_path,
        f"""#include <cstdlib>
#include <iostream>

#define FV_ASSERT(cond) \\
    do {{ \\
        if (!(cond)) {{ \\
            std::cerr << "Assertion failed: " #cond " at " << __FILE__ << ":" << __LINE__ << "\\n"; \\
            std::abort(); \\
        }} \\
    }} while (false)

int main() {{
    FV_ASSERT(true);
    std::cout << "{test_target} passed\\n";
    return 0;
}}
""",
    )

    cm = root / "tests/unit/CMakeLists.txt"
    text = cm.read_text(encoding="utf-8")
    snippet = (
        f"\nadd_executable({test_target} {test_target}.cpp)\n"
        f"target_link_libraries({test_target} PRIVATE firevision_core)\n"
        f"add_test(NAME {test_target} COMMAND {test_target})\n"
    )
    if f"add_executable({test_target} " not in text:
        cm.write_text(text.rstrip() + "\n" + snippet, encoding="utf-8")

    write_new(
        root / "DOCS/verification" / f"{kebab}-test-spec.md",
        f"""# Test Specification — `{test_target}`

- **Source:** `tests/unit/{test_target}.cpp`
- **CTest Target:** `{test_target}`
""",
    )
    print(f"PASS: Created CTest target '{test_target}' at tests/unit/{test_target}.cpp")


def create_module(root: pathlib.Path, raw_name: str) -> None:
    snake, kebab, pascal, upper = normalize_names(raw_name)
    mod_dir = root / "qnx" / kebab
    target = f"firevision_{snake}_module"

    write_new(
        mod_dir / "CMakeLists.txt",
        f"""add_library({target} STATIC
    src/{snake}_module.cpp
)

target_include_directories({target}
    PUBLIC
        "${{CMAKE_CURRENT_SOURCE_DIR}}/include"
)

target_link_libraries({target}
    PUBLIC
        firevision_core
        firevision_domain
)
""",
    )

    write_new(
        mod_dir / "include/firevision" / snake / f"{snake}_module.hpp",
        f"""#ifndef FIREVISION_QNX_{upper}_MODULE_HPP
#define FIREVISION_QNX_{upper}_MODULE_HPP

#include <cstdint>

namespace firevision::{snake} {{

class {pascal}Module final {{
public:
    {pascal}Module() noexcept = default;
    ~{pascal}Module() = default;

    {pascal}Module(const {pascal}Module&) = delete;
    {pascal}Module& operator=(const {pascal}Module&) = delete;

    [[nodiscard]] std::uint32_t module_id() const noexcept;
}};

}} // namespace firevision::{snake}

#endif // FIREVISION_QNX_{upper}_MODULE_HPP
""",
    )

    write_new(
        mod_dir / "src" / f"{snake}_module.cpp",
        f"""#include "firevision/{snake}/{snake}_module.hpp"

namespace firevision::{snake} {{

std::uint32_t {pascal}Module::module_id() const noexcept {{
    return 1U;
}}

}} // namespace firevision::{snake}
""",
    )

    write_new(
        mod_dir / "README.md",
        f"""# {pascal} Module (`qnx/{kebab}/`)

Native C++ module library `{target}` registered automatically in root `CMakeLists.txt`.
""",
    )

    insert_before_marker_or_append(
        root / "CMakeLists.txt",
        "\nif(FIREVISION_BUILD_TESTS)",
        f"add_subdirectory(qnx/{kebab})\n",
    )
    register_cproject_include(root, f"qnx/{kebab}/include")

    write_new(
        root / "DOCS/architecture" / f"module-{kebab}.md",
        f"""# {pascal} Module Architecture

- **Directory:** `qnx/{kebab}/`
- **CMake Target:** `{target}`
""",
    )
    print(f"PASS: Created QNX module '{target}' at qnx/{kebab}/")


def main() -> int:
    parser = argparse.ArgumentParser(description="FireVision Momentics Scaffolding Wizards")
    parser.add_argument("--root", default=".", help="Repository root path")
    parser.add_argument("kind", choices=["service", "ipc", "module", "test", "library"])
    parser.add_argument("name", help="Identifier name (e.g. telemetry_sink)")
    args = parser.parse_args()

    root = pathlib.Path(args.root).resolve()
    try:
        if args.kind == "service":
            create_service(root, args.name)
        elif args.kind == "ipc":
            create_ipc(root, args.name)
        elif args.kind == "module":
            create_module(root, args.name)
        elif args.kind == "test":
            create_test(root, args.name)
        elif args.kind == "library":
            create_library(root, args.name)
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
