cmake_minimum_required(VERSION 3.24)

project("bj")

add_executable(blackjack "main.cpp")


set_target_properties(blackjack PROPERTIES CXX_STANDARD 23)
