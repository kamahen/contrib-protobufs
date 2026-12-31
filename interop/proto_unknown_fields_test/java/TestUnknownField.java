import com.google.protobuf.Descriptors.Descriptor;
import com.google.protobuf.Descriptors.FieldDescriptor;
import com.google.protobuf.InvalidProtocolBufferException;
import com.google.protobuf.TextFormat;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HexFormat;

public class TestUnknownField {

  private static String toHex(byte[] bytes) {
    return HexFormat.of().formatHex(bytes);
  }

  public static void main(String[] args) throws Exception {
    if (args.length < 1) {
      System.err.println("Usage: java TestUnknownField <wire_file_path>");
      System.exit(2);
    }
    Path wirePath = Path.of(args[0]);

    // 1. Write v2 with extra field `note` and unknown enum `STATUS_ARCHIVED` (2).
    demo.v2.ItemProto.Item v2Msg =
        demo.v2.ItemProto.Item.newBuilder()
            .setId("SKU-42")
            .setQuantity(3)
            .setNote("handle with care")
            .setStatus(demo.v2.ItemProto.Status.STATUS_ARCHIVED)
            .build();

    byte[] wireBytes = v2Msg.toByteArray();
    Files.write(wirePath, wireBytes);

    // 2. Read back into v1.
    demo.v1.ItemProto.Item v1Msg = demo.v1.ItemProto.Item.parseFrom(Files.readAllBytes(wirePath));

    System.out.println("=== v2 Item (written) ===");
    System.out.print(TextFormat.printer().printToString(v2Msg));
    System.out.printf("file: %s (%dB): %s%n", wirePath, wireBytes.length, toHex(wireBytes));

    System.out.println("\n=== v1 Item (read back) ===");
    System.out.print(TextFormat.printer().printToString(v1Msg));
    System.out.printf("v1 status value: %d%n", v1Msg.getStatusValue());
    System.out.printf(
        "unknown_fields length: %d%n", v1Msg.getUnknownFields().getSerializedSize());

    // Round-trip v1 -> file -> v2.
    byte[] reEncoded = v1Msg.toByteArray();
    Files.write(wirePath, reEncoded);
    demo.v2.ItemProto.Item v2Roundtrip =
        demo.v2.ItemProto.Item.parseFrom(Files.readAllBytes(wirePath));
    System.out.println("\n=== v2 Item after v1 -> v2 round-trip ===");
    System.out.print(TextFormat.printer().printToString(v2Roundtrip));

    // Check A: Unknown enum constant (won't compile in v1).
    // demo.v1.ItemProto.Status badEnum = demo.v1.ItemProto.Status.STATUS_ARCHIVED;

    // Check B: Unknown field type (won't compile; plus runtime wire-type 7 check).
    // FieldDescriptor.Type badType = FieldDescriptor.Type.UNKNOWN_FAKE;
    try {
      demo.v1.ItemProto.Item.parseFrom(new byte[] {(5 << 3) | 7});
      System.out.println("\n[Check: wire type 7 parse] unexpectedly succeeded");
    } catch (InvalidProtocolBufferException ex) {
      System.out.printf("%n[Check: wire type 7 parse] caught: %s%n", ex.getMessage());
    }

    // Check C: Invalid UTF-8 in string field.
    try {
      demo.v1.ItemProto.Item.parseFrom(new byte[] {0x0a, 0x01, (byte) 0xff});
      System.out.println("[Check: invalid UTF-8 parse] unexpectedly succeeded");
    } catch (InvalidProtocolBufferException ex) {
      System.out.printf("[Check: invalid UTF-8 parse] caught: %s%n", ex.getMessage());
    }

    // Check D: Unknown top-level message name.
    Descriptor v1FileScope = demo.v1.ItemProto.Item.getDescriptor();
    FieldDescriptor missingField = v1FileScope.findFieldByName("does_not_exist");
    System.out.printf("[Check: unknown field name] found=%s%n", missingField != null);

    // Unknown top-level class reference (won't compile).
    // demo.v1.ItemProto.DoesNotExist missingMsg = null;
    System.out.println("[Check: unknown top-level message] commented out (compile error)");
  }
}
