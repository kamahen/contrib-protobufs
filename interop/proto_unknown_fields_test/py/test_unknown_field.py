from __future__ import annotations

import importlib
from pathlib import Path
import subprocess
import sys
import tempfile

from google.protobuf import descriptor_pb2, descriptor_pool, text_format
from google.protobuf.unknown_fields import UnknownFieldSet


def format_unknown_fields(msg) -> str:
    unknowns = UnknownFieldSet(msg)
    if len(unknowns) == 0:
        return "<none>"
    lines: list[str] = []
    for field in unknowns:
        lines.append(
            f"field_number={field.field_number} wire_type={field.wire_type} data={field.data!r}"
        )
    return "\n  ".join(lines)


def main() -> None:
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} <wire_file_path>", file=sys.stderr)
        sys.exit(2)

    wire_path = Path(sys.argv[1])
    base_dir = Path(__file__).resolve().parent
    proto_root = base_dir.parent / "proto" if (base_dir.parent / "proto").exists() else base_dir / "proto"

    with tempfile.TemporaryDirectory() as tmp:
        gen_dir = Path(tmp) / "gen"
        gen_dir.mkdir()

        sys.path.insert(0, str(gen_dir))
        v2_pb2 = importlib.import_module("gen.v2.item_pb2")
        v1_pb2 = importlib.import_module("gen.v1.item_pb2")

        # 1. Write v2 with extra field `note` and unknown enum `STATUS_ARCHIVED` (2) to argv[1].
        v2_msg = v2_pb2.Item(
            id="SKU-42",
            quantity=3,
            note="handle with care",
            status=v2_pb2.STATUS_ARCHIVED,
        )
        wire_bytes = v2_msg.SerializeToString()
        wire_path.write_bytes(wire_bytes)

        # Read back into v1.
        v1_msg = v1_pb2.Item()
        v1_msg.ParseFromString(wire_path.read_bytes())

        print("=== v2 Item (written) ===")
        print(type(v2_msg), " ".join(repr(v2_msg).splitlines()).strip())
        print(text_format.MessageToString(v2_msg).strip())
        print(f"file: {wire_path} ({len(wire_bytes)}B): {wire_bytes.hex()}")

        print("\n=== v1 Item (read back) ===")
        print(type(v1_msg), " ".join(repr(v1_msg).splitlines()).strip())
        print(text_format.MessageToString(v1_msg).strip())
        print(f"v1 status raw int: {v1_msg.status}")
        print("unknown_fields:", f"{format_unknown_fields(v1_msg)}")

        # Round-trip v1 -> file -> v2.
        wire_path.write_bytes(v1_msg.SerializeToString())
        v2_roundtrip = v2_pb2.Item()
        v2_roundtrip.ParseFromString(wire_path.read_bytes())
        print("\n=== v2 Item after v1 -> v2 round-trip ===")
        print(type(v2_roundtrip), " ".join(repr(v2_roundtrip).splitlines()).strip())
        print(text_format.MessageToString(v2_roundtrip).strip())

        # Check A: Unknown enum name lookup.
        print("\n[Check: unknown enum value/name]")
        try:
            _ = v1_pb2.Status.Value("STATUS_ARCHIVED")
        except ValueError as exc:
            print(f"  caught ValueError: {exc}")

        # Check B: Unknown field type (non-existent FieldDescriptor type + reserved wire type 7).
        print("\n[Check: unknown field type]")
        try:
            _ = descriptor_pb2.FieldDescriptorProto.TYPE_UNKNOWN_FAKE
        except AttributeError as exc:
            print(f"  caught AttributeError: {exc}")
        bad_wire_tag = bytes([(5 << 3) | 7])  # field 5, wire type 7 (invalid/reserved)
        v1_bad_wire = v1_pb2.Item()
        try:
            v1_bad_wire.ParseFromString(bad_wire_tag)
            print("  unexpectedly parsed wire type 7")
        except Exception as exc:
            print(f"  wire type 7 rejected ({type(exc).__name__}): {exc}")

        # Check C: Invalid UTF-8 in string field.
        print("\n[Check: invalid UTF-8]")
        invalid_utf8_bytes = v1_pb2.Item(id="\x00").SerializeToString()
        # Replace id bytes with raw 0xff (tag 0x0a, len 1, 0xff)
        raw_invalid_utf8 = b"\x0a\x01\xff"
        v1_utf8 = v1_pb2.Item()
        try:
            v1_utf8.ParseFromString(raw_invalid_utf8)
            _ = text_format.MessageToString(v1_utf8)
            print(f"  parsed without error (lenient): id_bytes={v1_utf8.id.encode('utf-8', 'surrogateescape')!r}")
        except Exception as exc:
            print(f"  caught invalid UTF-8 ({type(exc).__name__}): {exc}")
        _ = invalid_utf8_bytes

        # Check D: Unknown top-level message name.
        print("\n[Check: unknown top-level message name]")
        pool = descriptor_pool.Default()
        try:
            _ = pool.FindMessageTypeByName("demo.v1.DoesNotExist")
        except KeyError as exc:
            print(f"  caught KeyError: {exc}")

        # Check E: Unknown field name.
        print("\n[Check: unknown field name]")
        try:
            _ = v1_pb2.Item.DESCRIPTOR.fields_by_name["does_not_exist"]
        except KeyError as exc:
            print(f"  caught KeyError: {exc}")


if __name__ == "__main__":
    main()
