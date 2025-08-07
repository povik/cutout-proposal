set (CMAKE_CXX_STANDARD 20)
cmake_policy(SET CMP0078 NEW)
cmake_policy(SET CMP0086 NEW)

find_package(SWIG 4.0 REQUIRED)
include(UseSWIG)

swig_lib(NAME cut_swig
	NAMESPACE cut
	I_FILE cut.i
	SWIG_INCLUDES ${OPENSTA_HOME}
	SCRIPTS cut.tcl)

target_include_directories(cut_swig
	PUBLIC ${OPENSTA_HOME} ${OPENSTA_HOME}/include/sta/ .
	PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/../third_party/OpenSTA/include/sta)

find_library(TCL_READLINE_LIBRARY tclreadline REQUIRED)

add_executable(cut
	Cutout.cc
	main.cc)

target_include_directories(cut
	PUBLIC . ${OPENSTA_HOME} ${OPENSTA_HOME}/include/ ${CMAKE_CURRENT_BINARY_DIR}/../third_party/OpenSTA/include/sta)

target_link_libraries(cut_swig
	PRIVATE OpenSTA tclreadline)

target_link_libraries(cut
	PRIVATE cut_swig sta_swig)
