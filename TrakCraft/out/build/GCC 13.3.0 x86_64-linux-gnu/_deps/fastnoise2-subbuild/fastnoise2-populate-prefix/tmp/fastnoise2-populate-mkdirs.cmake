# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

file(MAKE_DIRECTORY
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastnoise2-src"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastnoise2-build"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastnoise2-subbuild/fastnoise2-populate-prefix"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastnoise2-subbuild/fastnoise2-populate-prefix/tmp"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastnoise2-subbuild/fastnoise2-populate-prefix/src/fastnoise2-populate-stamp"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastnoise2-subbuild/fastnoise2-populate-prefix/src"
  "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastnoise2-subbuild/fastnoise2-populate-prefix/src/fastnoise2-populate-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastnoise2-subbuild/fastnoise2-populate-prefix/src/fastnoise2-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/home/nexreon/Dokumenty/GitRepos/TrakCraft_TRAK_2026/TrakCraft/out/build/GCC 13.3.0 x86_64-linux-gnu/_deps/fastnoise2-subbuild/fastnoise2-populate-prefix/src/fastnoise2-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
