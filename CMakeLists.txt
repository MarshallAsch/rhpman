# Protocol buffers are used for the packet formats (model/proto/messages.proto).
# Prefer the protobuf CMake package config (modern protobuf, which pulls in
# abseil), and fall back to CMake's FindProtobuf module for older distro
# packages that do not ship a config file.
find_package(Protobuf CONFIG QUIET)
if(NOT Protobuf_FOUND)
  find_package(Protobuf MODULE REQUIRED)
endif()

if(TARGET protobuf::protoc)
  set(RHPMAN_PROTOC $<TARGET_FILE:protobuf::protoc>)
else()
  set(RHPMAN_PROTOC ${Protobuf_PROTOC_EXECUTABLE})
endif()

if(TARGET protobuf::libprotobuf)
  set(RHPMAN_PROTOBUF_LIB protobuf::libprotobuf)
else()
  set(RHPMAN_PROTOBUF_LIB ${Protobuf_LIBRARIES})
endif()

# Generate messages.pb.{h,cc} into <build>/model/proto so that the existing
# `#include "proto/messages.pb.h"` in the model sources resolves.
# device-profiles.proto is the schema of the --deviceProfiles config file
# (protobuf text format).
set(rhpman_proto_src ${CMAKE_CURRENT_SOURCE_DIR}/model/proto/messages.proto
                     ${CMAKE_CURRENT_SOURCE_DIR}/model/proto/device-profiles.proto)
set(rhpman_proto_out ${CMAKE_CURRENT_BINARY_DIR}/model)
set(rhpman_proto_cc ${rhpman_proto_out}/proto/messages.pb.cc
                    ${rhpman_proto_out}/proto/device-profiles.pb.cc)
set(rhpman_proto_h ${rhpman_proto_out}/proto/messages.pb.h
                   ${rhpman_proto_out}/proto/device-profiles.pb.h)

add_custom_command(
  OUTPUT ${rhpman_proto_cc} ${rhpman_proto_h}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${rhpman_proto_out}
  COMMAND ${RHPMAN_PROTOC} --cpp_out=${rhpman_proto_out}
          -I${CMAKE_CURRENT_SOURCE_DIR}/model ${rhpman_proto_src}
  DEPENDS ${rhpman_proto_src}
  COMMENT "Generating rhpman protobuf sources"
  VERBATIM
)

# Default --deviceProfiles file, absolute so runs from any directory (sem) find it.
add_compile_definitions(
  RHPMAN_DEFAULT_DEVICE_PROFILES="${CMAKE_CURRENT_SOURCE_DIR}/examples/config/device-profiles.textproto"
)

# Generated code is not ours to fix; keep its warnings from failing the build.
set_source_files_properties(
  ${rhpman_proto_cc} PROPERTIES GENERATED TRUE COMPILE_OPTIONS "-w"
                                SKIP_PRECOMPILE_HEADERS ON
)

build_lib(
  LIBNAME rhpman
  SOURCE_FILES
    model/rhpman.cc
    model/dataItem.cc
    model/storage.cc
    model/nsutil.cc
    model/rhpman-stats.cc
    model/table.cc
    model/logging.cc
    model/dataAccess.cc
    model/body-shadowing-loss-model.cc
    model/device-profiles.cc
    model/home-charging-mobility-model.cc
    helper/rhpman-helper.cc
    helper/phone-energy-helper.cc
    helper/data-access-helper.cc
    ${rhpman_proto_cc}
  HEADER_FILES
    model/rhpman.h
    model/storage.h
    model/dataItem.h
    model/rhpman-stats.h
    model/table.h
    model/dataAccess.h
    model/body-shadowing-loss-model.h
    model/device-profiles.h
    model/home-charging-mobility-model.h
    helper/rhpman-helper.h
    helper/phone-energy-helper.h
    helper/data-access-helper.h
  LIBRARIES_TO_LINK
    ${libcore}
    ${libstats}
    ${libaodv}
    ${libdsdv}
    ${libinternet}
    ${libmobility}
    ${libenergy}
    ${libwifi}
    ${libpropagation}
    ${libapplications}
    ${RHPMAN_PROTOBUF_LIB}
  TEST_SOURCES
    test/rhpman-test-suite.cc
    test/storage-tests.cc
    test/stats-tests.cc
    test/dataItem-tests.cc
    test/table-tests.cc
    test/rhpman-tests.cc
    test/algorithm-tests.cc
    test/params-tests.cc
    test/phone-tests.cc
    examples/simulation-params.cc
    examples/simulation-area.cc
)

target_include_directories(
  ${librhpman} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/model ${rhpman_proto_out}
)
if(NOT TARGET protobuf::libprotobuf)
  target_include_directories(${librhpman} PRIVATE ${Protobuf_INCLUDE_DIRS})
endif()
