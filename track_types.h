#pragma once

#include <array>
#include <vector>

// Keep these POD-ish so form_module can serialize them to ROOT.
// If form_module chokes on std::vector<Track>, fall back to
// parallel flat arrays (see HOWTO-track-matching.md §3.8).
//
// Use std::array instead of C arrays — Boost.PFR (used by phlex for
// type introspection) treats C arrays as multiple fields, breaking
// structured binding counts.

struct Track {
  int id = -1;
  std::array<float, 3> start_pos = {};   // x, y, z [cm]
  std::array<float, 3> end_pos = {};
  std::array<float, 3> start_dir = {};   // unit direction vector
  std::array<float, 3> end_dir = {};
  float length_3d = 0;                   // TMS: areal density; ND-LAr: track length [cm]
};

struct TrackMatch {
  int tms_track_id = -1;
  int ndlar_track_id = -1;
  float score = 0;            // 3D distance at start point — smaller is better
  float dx = 0, dy = 0, dz = 0;  // signed residuals
};
