#!/usr/bin/bash -e

# On Debian, requires having installed
# protobuf-compiler
# libprotobuf-java python3-protobuf libprotobuf-dev
# default-jdk

BASE=$(realpath $(dirname "$0"))

cd $BASE
mkdir -p py/gen java/gen pl/gen build

PATH=$HOME/src/swipl-devel/packages/protobufs/bootstrap/protoc-gen-swipl:$HOME/.local/lib/swipl/library/protobufs:$PATH
protoc --proto_path=proto --java_out=java/gen --python_out=py/gen --swipl_out=pl/gen v1/item.proto v2/item.proto

echo ============== PYTHON =============

cd $BASE/py
python3 test_unknown_field.py /tmp/unknown_field.py.wire

echo
echo ============== PROLOG =============

cd $BASE/pl
~/src/swipl-devel/build.gcc/src/swipl -q -g main -t halt test_unknown_field.pl

echo
echo ============== RAW ================
protoc --decode_raw </tmp/unknown_field.py.wire
echo ====
protoc --decode_raw </home/peter/src/swipl-devel/build.gcc/packages/protobufs/bootstrap/gen_pb/include/google/protobuf/descriptor.proto.wire

echo
echo ============== C++ ===============

cd $BASE/cpp
mkdir -p build

cmake -S . -B build
cmake --build build
echo
./build/test_unknown_field /tmp/unknown_field.cpp.wire

echo
echo ============== JAVA ===============

cd $BASE/java

PROTOBUF_JAR="/usr/share/java/protobuf.jar"

javac -cp "$PROTOBUF_JAR:gen:." -d build TestUnknownField.java

java -cp "build:$PROTOBUF_JAR:gen:." TestUnknownField /tmp/unknown_field.java.wire

# echo ===============

# mkdir -p gen
# protoc --proto_path=proto --go_out=gen --go_opt=module=example.com/proto_unknown_test/gen proto/v2/item.proto proto/v1/item.proto
# go mod tidy
# go run .  /tmp/unknown_field.go.wire
