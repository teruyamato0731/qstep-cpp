foreach(example IN ITEMS q_format scaled adc sensor dynamic saturation precision)
  add_executable(qstep_${example} ${example}.cpp)
  target_link_libraries(qstep_${example} PRIVATE qstep::qstep)
  target_compile_options(qstep_${example} PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Werror;-fno-exceptions;-fno-rtti>)
  if(BUILD_TESTING)
    add_test(NAME qstep_example_${example} COMMAND qstep_${example})
  endif()
endforeach()
