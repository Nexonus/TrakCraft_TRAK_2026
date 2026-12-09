# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

file(MAKE_DIRECTORY
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastsimd-src"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastsimd-build"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastsimd-subbuild/fastsimd-populate-prefix"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastsimd-subbuild/fastsimd-populate-prefix/tmp"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastsimd-subbuild/fastsimd-populate-prefix/src/fastsimd-populate-stamp"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastsimd-subbuild/fastsimd-populate-prefix/src"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastsimd-subbuild/fastsimd-populate-prefix/src/fastsimd-populate-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastsimd-subbuild/fastsimd-populate-prefix/src/fastsimd-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastsimd-subbuild/fastsimd-populate-prefix/src/fastsimd-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
