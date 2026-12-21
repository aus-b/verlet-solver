# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file LICENSE.rst or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION ${CMAKE_VERSION}) # this file comes with cmake

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "/home/austin/projects/verlet-solver/build/openmp/_deps/raygui-src")
  file(MAKE_DIRECTORY "/home/austin/projects/verlet-solver/build/openmp/_deps/raygui-src")
endif()
file(MAKE_DIRECTORY
  "/home/austin/projects/verlet-solver/build/openmp/_deps/raygui-build"
  "/home/austin/projects/verlet-solver/build/openmp/_deps/raygui-subbuild/raygui-populate-prefix"
  "/home/austin/projects/verlet-solver/build/openmp/_deps/raygui-subbuild/raygui-populate-prefix/tmp"
  "/home/austin/projects/verlet-solver/build/openmp/_deps/raygui-subbuild/raygui-populate-prefix/src/raygui-populate-stamp"
  "/home/austin/projects/verlet-solver/build/openmp/_deps/raygui-subbuild/raygui-populate-prefix/src"
  "/home/austin/projects/verlet-solver/build/openmp/_deps/raygui-subbuild/raygui-populate-prefix/src/raygui-populate-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/home/austin/projects/verlet-solver/build/openmp/_deps/raygui-subbuild/raygui-populate-prefix/src/raygui-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/home/austin/projects/verlet-solver/build/openmp/_deps/raygui-subbuild/raygui-populate-prefix/src/raygui-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
