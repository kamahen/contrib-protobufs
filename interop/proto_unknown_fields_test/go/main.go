package main

import (
	"encoding/hex"
	"fmt"
	"log"
	"os"

	"google.golang.org/protobuf/encoding/prototext"
	"google.golang.org/protobuf/proto"
	"google.golang.org/protobuf/reflect/protoreflect"

	itemv1 "example.com/proto_unknown_test/gen/v1"
	itemv2 "example.com/proto_unknown_test/gen/v2"
)

func main() {
	if len(os.Args) < 2 {
		fmt.Fprintf(os.Stderr, "Usage: %s <wire_file_path>\n", os.Args[0])
		os.Exit(2)
	}
	wirePath := os.Args[1]

	// 1. Write v2 with extra field `note` and unknown enum `STATUS_ARCHIVED` (2).
	v2Msg := &itemv2.Item{
		Id:       "SKU-42",
		Quantity: 3,
		Note:     "handle with care",
		Status:   itemv2.Status_STATUS_ARCHIVED,
	}
	wireBytes, err := proto.Marshal(v2Msg)
	if err != nil {
		log.Fatalf("marshal v2: %v", err)
	}
	if err := os.WriteFile(wirePath, wireBytes, 0o644); err != nil {
		log.Fatalf("write %s: %v", wirePath, err)
	}

	// 2. Read back into v1.
	diskBytes, err := os.ReadFile(wirePath)
	if err != nil {
		log.Fatalf("read %s: %v", wirePath, err)
	}
	v1Msg := &itemv1.Item{}
	if err := proto.Unmarshal(diskBytes, v1Msg); err != nil {
		log.Fatalf("unmarshal v1: %v", err)
	}

	opts := prototext.MarshalOptions{Multiline: true, Indent: "  "}
	fmt.Println("=== v2 Item (written) ===")
	fmt.Print(opts.Format(v2Msg))
	fmt.Printf("file: %s (%dB): %s\n", wirePath, len(wireBytes), hex.EncodeToString(wireBytes))

	fmt.Println("\n=== v1 Item (read back) ===")
	fmt.Print(opts.Format(v1Msg))
	fmt.Printf("v1 status enum value: %d\n", v1Msg.GetStatus())
	fmt.Printf("unknown_fields raw hex: %s\n", hex.EncodeToString(v1Msg.ProtoReflect().GetUnknown()))

	// Round-trip v1 -> file -> v2.
	reEncoded, err := proto.Marshal(v1Msg)
	if err != nil {
		log.Fatalf("marshal v1: %v", err)
	}
	if err := os.WriteFile(wirePath, reEncoded, 0o644); err != nil {
		log.Fatalf("write roundtrip: %v", err)
	}
	v2Roundtrip := &itemv2.Item{}
	if err := proto.Unmarshal(reEncoded, v2Roundtrip); err != nil {
		log.Fatalf("unmarshal roundtrip: %v", err)
	}
	fmt.Println("\n=== v2 Item after v1 -> v2 round-trip ===")
	fmt.Print(opts.Format(v2Roundtrip))

	// Check A: Unknown enum constant (won't compile in v1).
	// var badEnum itemv1.Status = itemv1.Status_STATUS_ARCHIVED

	// Check B: Unknown field type (won't compile; plus runtime wire-type 7 check).
	// var badKind protoreflect.Kind = protoreflect.UnknownFakeKind
	v1BadWire := &itemv1.Item{}
	errBadWire := proto.Unmarshal([]byte{(5 << 3) | 7}, v1BadWire)
	fmt.Printf("\n[Check: wire type 7 parse] err=%v\n", errBadWire)

	// Check C: Invalid UTF-8 in string field.
	v1UTF8 := &itemv1.Item{}
	errUTF8 := proto.Unmarshal([]byte{0x0a, 0x01, 0xff}, v1UTF8)
	fmt.Printf("[Check: invalid UTF-8 parse] err=%v\n", errUTF8)

	// Check D: Unknown top-level message name.
	missingMsg := v1Msg.ProtoReflect().Type().Descriptor().ParentFile().Messages().ByName("DoesNotExist")
	fmt.Printf("[Check: unknown top-level message] found=%v\n", missingMsg != nil)

	// Check E: Unknown field name.
	missingField := v1Msg.ProtoReflect().Descriptor().Fields().ByName(protoreflect.Name("does_not_exist"))
	fmt.Printf("[Check: unknown field name] found=%v\n", missingField != nil)
}
