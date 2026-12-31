% -*- mode: Prolog; coding:utf-8 -*-

:- module(test_unknown_field, [main/0]).

:- autoload(library(readutil), [read_stream_to_codes/2]).

:- use_module(library(protobufs)).
:- ensure_loaded(gen/v1/item_pb).
:- ensure_loaded(gen/v2/item_pb).

main :-
    % TODO: write/read the protobufs
    % For now, use /tmp/unknown_field.py.wire

    setup_call_cleanup(open('/tmp/unknown_field.py.wire', read, In, [encoding(octet),type(binary)]),
                       read_stream_to_codes(In, InCodes),
                       close(In)),
    protobuf_parse_from_codes(InCodes, 'demo.v2.Item', V2Item),
    print_term(v2:V2Item, []), nl,
    protobuf_parse_from_codes(InCodes, 'demo.v1.Item', V1Item),
    print_term(v1:V1Item, []), nl,
    protobuf_parse_from_codes(InCodes, '', UnknownItem),
    print_term(unknown:UnknownItem, []), nl,

    setup_call_cleanup(open( % '/home/peter/src/swipl-devel/packages/protobufs/golden_message.2.5.0',
                             '/home/peter/src/swipl-devel/build.gcc/packages/protobufs/bootstrap/gen_pb/include/google/protobuf/descriptor.proto.wire',
                             read, Gold, [encoding(octet),type(binary)]),
                       read_stream_to_codes(Gold, GoldCodes),
                       close(Gold)),
    protobuf_parse_from_codes(GoldCodes, '', GoldItem),
    print_term(gold:GoldItem, []), nl,

    true.
