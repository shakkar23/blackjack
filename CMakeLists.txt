cmake_minimum_required(VERSION 3.24)

project("bj")
include(FetchContent)

# It is much easier to pull the "Boost" super-project at a specific tag
# This gives you access to all header-only modules (like rational and multiprecision)
FetchContent_Declare(
  Boost
  URL https://github.com/boostorg/boost/releases/download/boost-1.91.0-1/boost-1.91.0-1-cmake.tar.gz
)
FetchContent_MakeAvailable(Boost)

add_executable(blackjack "main.cpp")

target_link_libraries(blackjack PRIVATE boost_rational boost_multiprecision)

set_target_properties(blackjack PROPERTIES CXX_STANDARD 23)
