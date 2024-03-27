aux_source_directory("." curSrc)
add_executable("encrypt_test" ${curSrc})
target_link_libraries("encrypt_test" glog gtest ssl crypto  pthread)
