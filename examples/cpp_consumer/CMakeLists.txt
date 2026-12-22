cmake_minimum_required(VERSION 3.16)
project(cpp_consumer_example LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(UniversalQRBarcodeReader REQUIRED)

add_executable(cpp_consumer_example main.cpp)
target_link_libraries(cpp_consumer_example PRIVATE UniversalQR::BarcodeReader)
