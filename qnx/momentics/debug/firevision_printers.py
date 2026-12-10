"""GDB pretty-printers for FireVision domain, geometry, time, and status types."""

try:
    import gdb
except ImportError:  # Allows syntax checks outside GDB Python host
    gdb = None


class _TypedIdPrinter:
    def __init__(self, val):
        self.val = val

    def to_string(self):
        raw = int(self.val["value_"])
        tname = str(self.val.type.strip_typedefs())
        return f"{tname}({raw})"


class _DurationPrinter:
    def __init__(self, val):
        self.val = val

    def to_string(self):
        ns = int(self.val["ns_"])
        return f"Duration({ns} ns / {ns / 1_000_000.0:.3f} ms)"


class _TimestampPrinter:
    def __init__(self, val):
        self.val = val

    def to_string(self):
        ns = int(self.val["ns_"])
        dom = "System" if int(self.val["domain_"]) == 1 else "Steady"
        return f"Timestamp({dom}, {ns} ns)"


class _Point3DPrinter:
    def __init__(self, val):
        self.val = val

    def to_string(self):
        return (
            f"Point3D({float(self.val['x']):.3f}, "
            f"{float(self.val['y']):.3f}, {float(self.val['z']):.3f})"
        )


class _Vector3DPrinter:
    def __init__(self, val):
        self.val = val

    def to_string(self):
        return (
            f"Vector3D({float(self.val['dx']):.3f}, "
            f"{float(self.val['dy']):.3f}, {float(self.val['dz']):.3f})"
        )


class _StatusPrinter:
    def __init__(self, val):
        self.val = val

    def to_string(self):
        code = int(self.val["code"])
        msg = str(self.val["message"])
        return f"Status(code={code}, message={msg})"


def register_firevision_printers(objfile=None):
    if gdb is None:
        return
    pp = gdb.printing.RegexpCollectionPrettyPrinter("FireVision")
    pp.add_printer("TypedId", r"^firevision::domain::ids::TypedId<.*>$", _TypedIdPrinter)
    pp.add_printer("Duration", r"^firevision::time::Duration$", _DurationPrinter)
    pp.add_printer("Timestamp", r"^firevision::time::Timestamp$", _TimestampPrinter)
    pp.add_printer("Point3D", r"^firevision::geometry::Point3D$", _Point3DPrinter)
    pp.add_printer("Vector3D", r"^firevision::geometry::Vector3D$", _Vector3DPrinter)
    pp.add_printer("Status", r"^firevision::core::Status$", _StatusPrinter)
    gdb.printing.register_pretty_printer(objfile, pp, replace=True)


if gdb is not None:
    register_firevision_printers(gdb.current_objfile())
