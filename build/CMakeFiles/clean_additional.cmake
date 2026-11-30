# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "")
  file(REMOVE_RECURSE
  [[CMakeFiles\CPULoadBalancer_autogen.dir\AutogenUsed.txt]]
  [[CMakeFiles\CPULoadBalancer_autogen.dir\ParseCache.txt]]
  "CPULoadBalancer_autogen"
  )
endif()
