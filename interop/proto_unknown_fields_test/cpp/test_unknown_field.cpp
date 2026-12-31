#include <cassert>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

#include <google/protobuf/descriptor.h>
#include <google/protobuf/text_format.h>
#include <google/protobuf/unknown_field_set.h>

#include "v1/item.pb.h"
#include "v2/item.pb.h"

namespace {

std::string HexEncode(const std::string& bytes) {
  std::ostringstream oss;
  oss << std::hex << std::setfill('0');
  for (unsigned char b : bytes) {
    oss << std::setw(2) << static_cast<unsigned int>(b);
  }
  return oss.str();
}

std::string FormatText(const google::protobuf::Message& msg) {
  std::string out;
  google::protobuf::TextFormat::PrintToString(msg, &out);
  while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) {
    out.pop_back();
  }
  return out;
}

void WriteFile(const std::string& path, const std::string& data) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out) {
    std::cerr << "Failed to open file for writing: " << path << '\n';
    std::exit(1);
  }
  out.write(data.data(), static_cast<std::streamsize>(data.size()));
}

std::string ReadFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) {
    std::cerr << "Failed to open file for reading: " << path << '\n';
    std::exit(1);
  }
  const auto size = in.tellg();
  std::string data(static_cast<std::size_t>(size), '\0');
  in.seekg(0);
  if (size > 0 && !in.read(data.data(), size)) {
    std::cerr << "Failed to read file: " << path << '\n';
    std::exit(1);
  }
  return data;
}

void PrintUnknownFields(const google::protobuf::Message& msg) {
  const auto& reflection = *msg.GetReflection();
  const auto& unknowns = reflection.GetUnknownFields(msg);
  if (unknowns.empty()) {
    std::cout << "  <none>\n";
    return;
  }
  for (int i = 0; i < unknowns.field_count(); ++i) {
    const auto& field = unknowns.field(i);
    std::cout << "  field_number=" << field.number()
              << " type=" << field.type();
    switch (field.type()) {
      case google::protobuf::UnknownField::TYPE_VARINT:
        std::cout << " varint=" << field.varint();
        break;
      case google::protobuf::UnknownField::TYPE_FIXED32:
        std::cout << " fixed32=" << field.fixed32();
        break;
      case google::protobuf::UnknownField::TYPE_FIXED64:
        std::cout << " fixed64=" << field.fixed64();
        break;
      case google::protobuf::UnknownField::TYPE_LENGTH_DELIMITED:
        std::cout << " bytes_hex=" << HexEncode(field.length_delimited());
        break;
      case google::protobuf::UnknownField::TYPE_GROUP:
        std::cout << " group_fields=" << field.group().field_count();
        break;
    }
    std::cout << '\n';
  }
}

}  // namespace

int main(int argc, char* argv[]) {
  if (argc < 2) {
    std::cerr << "Usage: " << argv[0] << " <wire_file_path>\n";
    return 2;
  }
  const std::string wire_path = argv[1];

  // 1. Write v2 with extra field `note` and unknown enum `STATUS_ARCHIVED` (2).
  demo::v2::Item v2_msg;
  v2_msg.set_id("SKU-42");
  v2_msg.set_quantity(3);
  v2_msg.set_note("handle with care");
  v2_msg.set_status(demo::v2::STATUS_ARCHIVED);

  std::string wire_bytes;
  assert(v2_msg.SerializeToString(&wire_bytes));
  WriteFile(wire_path, wire_bytes);

  // 2. Read back into v1.
  demo::v1::Item v1_msg;
  assert(v1_msg.ParseFromString(ReadFile(wire_path)));

  std::cout << "=== v2 Item (written) ===\n"
            << FormatText(v2_msg) << '\n'
            << "file: " << wire_path << " (" << wire_bytes.size()
            << "B): " << HexEncode(wire_bytes) << '\n';

  std::cout << "\n=== v1 Item (read back) ===\n"
            << FormatText(v1_msg) << '\n'
            << "v1 status raw int: " << static_cast<int>(v1_msg.status()) << '\n'
            << "unknown_fields:\n";
  PrintUnknownFields(v1_msg);

  // Round-trip v1 -> file -> v2.
  std::string re_encoded;
  assert(v1_msg.SerializeToString(&re_encoded));
  WriteFile(wire_path, re_encoded);
  demo::v2::Item v2_roundtrip;
  assert(v2_roundtrip.ParseFromString(ReadFile(wire_path)));
  std::cout << "\n=== v2 Item after v1 -> v2 round-trip ===\n"
            << FormatText(v2_roundtrip) << '\n';

  // Check A: Unknown enum enumerator (won't compile in v1).
  // demo::v1::Status bad_enum = demo::v1::STATUS_ARCHIVED;

  // Check B: Unknown field type (won't compile; plus runtime wire-type 7 check).
  // const auto bad_type = google::protobuf::FieldDescriptor::TYPE_UNKNOWN_FAKE;
  demo::v1::Item v1_bad_wire;
  const std::string bad_wire_tag(1, static_cast<char>((5U << 3) | 7U));
  std::cout << "\n[Check: wire type 7 parse] ok="
            << v1_bad_wire.ParseFromString(bad_wire_tag) << '\n';

  // Check C: Invalid UTF-8 in string field.
  demo::v1::Item v1_utf8;
  const std::string invalid_utf8("\x0a\x01\xff", 3);
  std::cout << "[Check: invalid UTF-8 parse] ok="
            << v1_utf8.ParseFromString(invalid_utf8) << '\n';

  // Check D: Unknown top-level message name.
  const auto* missing_msg =
      google::protobuf::DescriptorPool::generated_pool()->FindMessageTypeByName(
          "demo.v1.DoesNotExist");
  std::cout << "[Check: unknown top-level message] found="
            << (missing_msg != nullptr) << '\n';

  // Check E: Unknown field name.
  const auto* missing_field =
      demo::v1::Item::descriptor()->FindFieldByName("does_not_exist");
  std::cout << "[Check: unknown field name] found="
            << (missing_field != nullptr) << '\n';

  return 0;
}
