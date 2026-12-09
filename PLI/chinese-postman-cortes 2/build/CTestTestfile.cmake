# CMake generated Testfile for 
# Source directory: /Users/erickfreitas/Desktop/Mesa - Erick’s MacBook Air/Mestrado-IC-Unicamp/PLI/chinese-postman-cortes
# Build directory: /Users/erickfreitas/Desktop/Mesa - Erick’s MacBook Air/Mestrado-IC-Unicamp/PLI/chinese-postman-cortes/build
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test("check_all_instances" "/opt/homebrew/bin/cmake" "-DEXECUTABLE=/Users/erickfreitas/Desktop/Mesa - Erick’s MacBook Air/Mestrado-IC-Unicamp/PLI/chinese-postman-cortes/build/bin/ex_chinese_postman_cuts" "-DINSTANCE_DIR=/Users/erickfreitas/Desktop/Mesa - Erick’s MacBook Air/Mestrado-IC-Unicamp/PLI/chinese-postman-cortes/instances" "-P" "/Users/erickfreitas/Desktop/Mesa - Erick’s MacBook Air/Mestrado-IC-Unicamp/PLI/chinese-postman-cortes/scripts/check_all_instances.cmake")
set_tests_properties("check_all_instances" PROPERTIES  LABELS "chinese-postman" _BACKTRACE_TRIPLES "/Users/erickfreitas/Desktop/Mesa - Erick’s MacBook Air/Mestrado-IC-Unicamp/PLI/chinese-postman-cortes/CMakeLists.txt;92;add_test;/Users/erickfreitas/Desktop/Mesa - Erick’s MacBook Air/Mestrado-IC-Unicamp/PLI/chinese-postman-cortes/CMakeLists.txt;0;")
subdirs("lemon-build")
