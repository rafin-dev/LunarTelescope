cmake_minimum_required(VERSION 3.5)
project(LunarTelescope)

include_directories(./)

add_library(LunarTelescope 
	"LunarTelescope.ixx"
	"LunarTelescope.cpp")

set_property(TARGET LunarTelescope PROPERTY CXX_STANDARD 23)
