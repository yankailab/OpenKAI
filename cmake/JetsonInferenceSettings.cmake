# The legacy bindings can detect the same interpreter more than once and
# define duplicate targets. OpenKAI only uses the C++ libraries.
set(CMAKE_DISABLE_FIND_PACKAGE_Python3 ON)
set(CMAKE_DISABLE_FIND_PACKAGE_PythonInterp ON)
set(CMAKE_DISABLE_FIND_PACKAGE_PythonLibs ON)
set(PYTHONLIBS_FOUND FALSE)

# Jetson's FindCUDA also asks for the obsolete device library with CUDA 12.6+.
# Only libcublas is needed.
set(CUDA_cublas_device_LIBRARY "")
