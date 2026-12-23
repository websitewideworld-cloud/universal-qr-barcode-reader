cmake_minimum_required(VERSION 3.16)

project(UniversalQRBarcodeReader VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BARCODE_BUILD_EXAMPLES "Build C API examples" ON)
option(BARCODE_BUILD_TESTS "Build unit and integration tests" ON)
option(BARCODE_BUILD_SHARED "Build shared library for FFI/mobile" OFF)

if(BARCODE_BUILD_SHARED)
    set(BARCODE_LIB_TYPE SHARED)
else()
    set(BARCODE_LIB_TYPE STATIC)
endif()

add_library(universal_qr_barcode_reader ${BARCODE_LIB_TYPE}
    src/c_api/barcode_c_api.cpp
    src/image/gray_image.cpp
    src/detection/scanline.cpp
    src/detection/postal_sampler.cpp
    src/decoders/common/code128_decoder.cpp
    src/decoders/common/code39_decoder.cpp
    src/decoders/common/code93_decoder.cpp
    src/decoders/code2of5/itf_decoder.cpp
    src/decoders/code2of5/standard_2of5_decoder.cpp
    src/decoders/code2of5/iata_2of5_decoder.cpp
    src/decoders/code2of5/datalogic_2of5_decoder.cpp
    src/decoders/common/codabar_decoder.cpp
    src/decoders/common/ean_upc_decoder.cpp
    src/decoders/msi/msi_decoder.cpp
    src/decoders/code11/code11_decoder.cpp
    src/decoders/common/telepen_decoder.cpp
    src/decoders/pharmacode/pharmacode_one_track_decoder.cpp
    src/decoders/common/databar_omni_decoder.cpp
    src/decoders/other/dx_film_edge_decoder.cpp
    src/decoders/code2of5/matrix_2of5_decoder.cpp
    src/decoders/postal/fim_decoder.cpp
    src/decoders/other/code32_decoder.cpp
    src/decoders/other/pzn_decoder.cpp
    src/decoders/common/databar_limited_decoder.cpp
    src/decoders/msi/uk_plessey_decoder.cpp
    src/decoders/other/channel_code_decoder.cpp
    src/decoders/other/flattermarken_decoder.cpp
    src/decoders/other/bc412_decoder.cpp
    src/decoders/postal/postnet_decoder.cpp
    src/decoders/postal/planet_decoder.cpp
    src/decoders/postal/rm4scc_decoder.cpp
    src/decoders/postal/kix_decoder.cpp
    src/decoders/postal/auspost_decoder.cpp
    src/decoders/postal/imb_decoder.cpp
    src/decoders/postal/japanpost_decoder.cpp
    src/decoders/postal/mailmark_decoder.cpp
    src/decoders/postal/cepnet_decoder.cpp
    src/decoders/postal/korea_post_decoder.cpp
    src/decoders/common/databar_expanded_decoder.cpp
    src/decoders/common/databar_stacked_decoder.cpp
    src/decoders/pharmacode/pharmacode_two_track_decoder.cpp
    src/decoders/common/gs1_128_decoder.cpp
    src/decoders/code2of5/itf14_decoder.cpp
    src/decoders/common/ean_addon_decoder.cpp
    src/decoders/code2of5/itf_variants_decoder.cpp
    src/decoders/code2of5/industrial_2of5_decoder.cpp
    src/decoders/common/databar_variants_decoder.cpp
    src/decoders/common/codablock_f_decoder.cpp
    src/decoders/common/stacked_1d_decoder.cpp
    src/decoders/other/patch_code_decoder.cpp
    src/decoders/postal/postal_variants_decoder.cpp
    src/decoders/other/code39_variants_decoder.cpp
    src/decoders/common/extended_variants_decoder.cpp
    src/decoders/postal/batch9_postal_decoder.cpp
    src/decoders/other/batch11_decoders.cpp
    src/decoders/code2of5/nec_2of5_decoder.cpp
    src/decoders/postal/upu_id_tag_decoder.cpp
    src/decoders/other/posicode_decoder.cpp
    src/2d/common/adaptive_threshold.cpp
    src/2d/common/perspective_transform.cpp
    src/2d/common/gf_rs.cpp
    src/2d/qr/qr_decoder.cpp
    src/2d/datamatrix/dm_decoder.cpp
    src/2d/aztec/aztec_decoder.cpp
    src/2d/pdf417/pdf417_decoder.cpp
    src/2d/maxicode/maxicode_decoder.cpp
    src/2d/micropdf417/micropdf417_decoder.cpp
    src/2d/rmqr/rmqr_decoder.cpp
    src/2d/dotcode/dotcode_decoder.cpp
    src/2d/hanxin/hanxin_decoder.cpp
    src/2d/gridmatrix/gridmatrix_decoder.cpp
    src/2d/codeone/codeone_decoder.cpp
    src/2d/gs1_composite/gs1_composite_decoder.cpp
    src/2d/qr/qr_model1_decoder.cpp
    src/2d/ultracode/ultracode_decoder.cpp
    src/2d/jabcode/jabcode_decoder.cpp
)
add_library(UniversalQR::BarcodeReader ALIAS universal_qr_barcode_reader)
set_target_properties(universal_qr_barcode_reader PROPERTIES EXPORT_NAME BarcodeReader)

target_include_directories(universal_qr_barcode_reader
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

if(MSVC)
    target_compile_options(universal_qr_barcode_reader PRIVATE /W4)
else()
    target_compile_options(universal_qr_barcode_reader PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BARCODE_BUILD_EXAMPLES)
    add_executable(barcode_c_example examples/c/basic_example.c)
    target_link_libraries(barcode_c_example PRIVATE UniversalQR::BarcodeReader)
endif()

if(BARCODE_BUILD_TESTS)
    enable_testing()
    add_executable(test_c_api tests/unit/test_c_api.c)
    target_link_libraries(test_c_api PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_c_api COMMAND test_c_api)

    add_executable(test_code128 tests/unit/test_code128.c)
    target_link_libraries(test_code128 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_code128 COMMAND test_code128 ${CMAKE_SOURCE_DIR}/tests/test_vectors)

    add_executable(test_code39 tests/unit/test_code39.c)
    target_link_libraries(test_code39 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_code39 COMMAND test_code39)

    add_executable(test_code93 tests/unit/test_code93.c)
    target_link_libraries(test_code93 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_code93 COMMAND test_code93)

    add_executable(test_itf tests/unit/test_itf.c)
    target_link_libraries(test_itf PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_itf COMMAND test_itf)

    add_executable(test_code2of5_std tests/unit/test_code2of5_std.c)
    target_link_libraries(test_code2of5_std PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_code2of5_std COMMAND test_code2of5_std)

    add_executable(test_code2of5_iata tests/unit/test_code2of5_iata.c)
    target_link_libraries(test_code2of5_iata PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_code2of5_iata COMMAND test_code2of5_iata)

    add_executable(test_code2of5_datalogic tests/unit/test_code2of5_datalogic.c)
    target_link_libraries(test_code2of5_datalogic PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_code2of5_datalogic COMMAND test_code2of5_datalogic)

    add_executable(test_codabar tests/unit/test_codabar.c)
    target_link_libraries(test_codabar PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_codabar COMMAND test_codabar)

    add_executable(test_ean_upc tests/unit/test_ean_upc.c)
    target_link_libraries(test_ean_upc PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_ean_upc COMMAND test_ean_upc)

    add_executable(test_msi_code11 tests/unit/test_msi_code11.c)
    target_link_libraries(test_msi_code11 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_msi_code11 COMMAND test_msi_code11)

    add_executable(test_telepen_pharma tests/unit/test_telepen_pharma.c)
    target_link_libraries(test_telepen_pharma PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_telepen_pharma COMMAND test_telepen_pharma)

    add_executable(test_databar_dx tests/unit/test_databar_dx.c)
    target_link_libraries(test_databar_dx PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_databar_dx COMMAND test_databar_dx)

    add_executable(test_batch4 tests/unit/test_batch4.c)
    target_link_libraries(test_batch4 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_batch4 COMMAND test_batch4)

    add_executable(test_batch5 tests/unit/test_batch5.c)
    target_link_libraries(test_batch5 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_batch5 COMMAND test_batch5)

    add_executable(test_batch6 tests/unit/test_batch6.c)
    target_link_libraries(test_batch6 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_batch6 COMMAND test_batch6)

    add_executable(test_batch7 tests/unit/test_batch7.c)
    target_link_libraries(test_batch7 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_batch7 COMMAND test_batch7)

    add_executable(test_batch8 tests/unit/test_batch8.c)
    target_link_libraries(test_batch8 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_batch8 COMMAND test_batch8)

    add_executable(test_batch9 tests/unit/test_batch9.c)
    target_link_libraries(test_batch9 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_batch9 COMMAND test_batch9)

    add_executable(test_batch11 tests/unit/test_batch11.c)
    target_link_libraries(test_batch11 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_batch11 COMMAND test_batch11)

    add_executable(test_batch12 tests/unit/test_batch12.c)
    target_link_libraries(test_batch12 PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_batch12 COMMAND test_batch12)

    add_executable(test_batch13_regressions tests/unit/test_batch13_regressions.c)
    target_link_libraries(test_batch13_regressions PRIVATE UniversalQR::BarcodeReader)
    add_test(NAME test_batch13_regressions COMMAND test_batch13_regressions)

    find_package(Threads REQUIRED)
    add_executable(test_security_threads tests/unit/test_security_threads.cpp)
    target_link_libraries(test_security_threads PRIVATE UniversalQR::BarcodeReader Threads::Threads)
    add_test(NAME test_security_threads COMMAND test_security_threads)

    add_executable(test_2d_decoders tests/unit/test_2d_decoders.cpp)
    target_link_libraries(test_2d_decoders PRIVATE UniversalQR::BarcodeReader)
    target_include_directories(test_2d_decoders PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME test_2d_decoders COMMAND test_2d_decoders)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(TARGETS universal_qr_barcode_reader
    EXPORT UniversalQRBarcodeReaderTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY include/barcode
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(EXPORT UniversalQRBarcodeReaderTargets
    FILE UniversalQRBarcodeReaderTargets.cmake
    NAMESPACE UniversalQR::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/UniversalQRBarcodeReader
)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/UniversalQRBarcodeReaderConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/UniversalQRBarcodeReaderConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/UniversalQRBarcodeReader
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/UniversalQRBarcodeReaderConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/UniversalQRBarcodeReaderConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/UniversalQRBarcodeReaderConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/UniversalQRBarcodeReader
)
