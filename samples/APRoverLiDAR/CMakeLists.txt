add_executable(APRoverLiDAR
  main.cpp
  w_APRoverLiDAR.cpp
  w_APRoverLiDAR.h
)
target_link_libraries(APRoverLiDAR PRIVATE OpenKAI::OpenKAI)
