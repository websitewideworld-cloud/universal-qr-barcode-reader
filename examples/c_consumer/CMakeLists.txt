cmake_minimum_required(VERSION 3.16)
project(c_consumer_example LANGUAGES C)

find_package(UniversalQRBarcodeReader REQUIRED)

add_executable(c_consumer_example main.c)
target_link_libraries(c_consumer_example PRIVATE UniversalQR::BarcodeReader)
