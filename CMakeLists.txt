cmake_minimum_required(VERSION 3.20)
project(trader LANGUAGES CXX)

#find_package(Boost 1.74 REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(Threads REQUIRED)

add_executable(trader
    #src/analyzer.cpp
    #src/business_logic.cpp
    #src/kite_broker.cpp
    src/main.cpp
    #src/paper_broker.cpp
    #src/scheduler.cpp
    #src/text_protocol.cpp
    #src/trader.cpp
    #src/websocket_server.cpp
)

target_include_directories(trader PRIVATE
    include
    /usr/local/include
)

target_compile_features(trader PRIVATE cxx_std_17)
option(TRADER_DEBUG_BUILD "Build trader with debug symbols and no optimization" OFF)
if(TRADER_DEBUG_BUILD)
  if(MSVC)
    target_compile_options(trader PRIVATE /Zi /Od)
    target_link_options(trader PRIVATE /DEBUG)
  else()
    target_compile_options(trader PRIVATE -g -O0)
    target_link_options(trader PRIVATE -g)
  endif()
endif()

target_compile_definitions(trader PRIVATE BOOST_ERROR_CODE_HEADER_ONLY)
target_link_libraries(trader PRIVATE Threads::Threads OpenSSL::SSL OpenSSL::Crypto SQLite::SQLite3)
#target_compile_options(trader PRIVATE -Wall -Wextra -Wpedantic -w)
target_compile_options(trader PRIVATE -w)

# Link TA-Lib (0.8.x uses ta-lib; older builds sometimes use ta_lib) and math library
find_library(TALIB_LIB NAMES ta-lib ta_lib)
if(TALIB_LIB)
  target_link_libraries(trader PRIVATE ${TALIB_LIB} m)
else()
  target_link_libraries(trader PRIVATE ta-lib m)
endif()

#include(CTest)
#if(BUILD_TESTING)
 #   add_executable(trader_tests
  #      src/analyzer.cpp
        #tests/test_trader.cpp
        #src/business_logic.cpp
        #src/text_protocol.cpp
        #src/trader.cpp
   # )
   # target_include_directories(trader_tests PRIVATE
    #    include
        #${Boost_INCLUDE_DIRS}
        #include/cppkiteconnect/include
    #)
   # target_compile_features(trader_tests PRIVATE cxx_std_17)
   # target_link_libraries(trader_tests PRIVATE Threads::Threads)
   # target_compile_options(trader_tests PRIVATE -Wall -Wextra -Wpedantic)
   # add_test(NAME trader_tests COMMAND trader_tests)
#endif()