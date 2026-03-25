cmake_minimum_required(VERSION 3.31)
project(phlex_track_matching VERSION 0.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Boost REQUIRED json)
find_package(TBB REQUIRED)
find_package(spdlog REQUIRED)
find_package(phlex REQUIRED)

# --- Track matching PoC ---

# TMS track provider (reads Reco_Tree from ROOT file)
find_package(ROOT REQUIRED COMPONENTS Tree RIO)
add_library(tms_tracks_source MODULE tms_tracks_source.cpp)
target_link_libraries(tms_tracks_source PRIVATE phlex::module ROOT::Tree ROOT::RIO)

# ND-LAr track provider (DLP ML-reco HDF5 summary reader)
find_package(HDF5 REQUIRED COMPONENTS CXX)
add_library(ndlar_tracks_source MODULE
  ndlar_tracks_source.cpp
  ndlar_h5/NDLArDLPH5DatasetReader.cxx
  ndlar_h5/DLP_h5_classes.cxx
  ndlar_h5/readH5/DatasetBuffer.cxx
  ndlar_h5/readH5/H5DataView.cxx
  ndlar_h5/readH5/IH5Viewer.cxx
)

target_include_directories(ndlar_tracks_source PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/ndlar_h5
  ${HDF5_INCLUDE_DIRS}
)

# Note: depending on CMake's FindHDF5 mode, imported targets like HDF5::CXX
# may not exist. Link using variables for portability.
target_link_libraries(ndlar_tracks_source PRIVATE
  phlex::module
  ${HDF5_CXX_LIBRARIES}
  ${HDF5_LIBRARIES}
)

# Debug matcher (produces match_summary)
add_library(track_matcher MODULE track_matcher.cpp)
target_link_libraries(track_matcher PRIVATE phlex::module)
