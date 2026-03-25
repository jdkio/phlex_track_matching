#include "phlex/module.hpp"
#include "phlex/configuration.hpp"

#include "track_types.h"

#include <cmath>
#include <limits>
#include <tuple>
#include <vector>

using namespace phlex;

// Nearest-neighbor matching by 3D distance at the start point.
// For each TMS track, find the closest ND-LAr track within max_dist.
//
// For debugging/plumbing: only output summary scalars per spill.
//
// ND-LAr ↔ TMS matching debug summary.
//
// This follows the spirit of ND_CAFMaker's matcher:
//   - Project ND-LAr tracks forward to the TMS front face z-plane
//   - Compute transverse residuals (dx, dy) at that plane
//   - Use transverse distance sqrt(dx^2+dy^2) as the score
//
// We compute, for each TMS track, its nearest ND-LAr neighbor by transverse distance.
// Then we summarize the distribution of those per-track best distances/residuals.
//
// Outputs (per spill):
//   n_tms_tracks, n_ndlar_tracks
//   n_matches              (# TMS tracks with best_trans < max_dist)
//   min_best_dist, max_best_dist     (transverse distance at TMS z-plane)
//   min_abs_dx, min_abs_dy          (for the *best* pairing per TMS track)
//   min_abs_dz                      (min |tms.start_z - z_plane| as a sanity check)
//
// If there are no ND-LAr tracks (or no TMS tracks), distance/residual outputs are NaN.
static std::vector<float>
match_tracks_summary(std::vector<Track> const& tms,
                     std::vector<Track> const& ndlar,
                     float max_dist)
{
  float const n_tms = static_cast<float>(tms.size());
  float const n_ndlar = static_cast<float>(ndlar.size());

  // Output vector layout (fixed):
  //  0 n_tms_tracks
  //  1 n_ndlar_tracks
  //  2 n_matches
  //  3 min_best_dist
  //  4 max_best_dist
  //  5 min_abs_dx
  //  6 min_abs_dy
  //  7 min_abs_dz
  std::vector<float> out(8, std::numeric_limits<float>::quiet_NaN());
  out[0] = n_tms;
  out[1] = n_ndlar;

  if (n_tms == 0.f || n_ndlar == 0.f) {
    out[2] = 0.f;
    return out;
  }

  // Geometry constants copied from ND_CAFMaker (cm)
  constexpr float tms_z_plane = 1136.2f;  // front face of TMS

  auto project_lar_to_tms_plane = [](Track const& lar) -> std::array<float, 3> {
    // Use the downstream end and end_dir (like CAFMaker's lar_track.end and lar_track.enddir)
    float const x = lar.end_pos[0];
    float const y = lar.end_pos[1];
    float const z = lar.end_pos[2];
    float const dx = lar.end_dir[0];
    float const dy = lar.end_dir[1];
    float const dz = lar.end_dir[2];

    // If dz is ~0, projection is ill-defined; return NaNs so it won't be selected.
    if (std::fabs(dz) < 1e-6f) {
      float nan = std::numeric_limits<float>::quiet_NaN();
      return {nan, nan, nan};
    }

    float const delta_z = tms_z_plane - z;
    float const proj_x = x + dx * (delta_z / dz);
    float const proj_y = y + dy * (delta_z / dz);
    return {proj_x, proj_y, tms_z_plane};
  };

  int n_matches = 0;

  float min_best = std::numeric_limits<float>::infinity();
  float max_best = -std::numeric_limits<float>::infinity();

  float min_abs_dx = std::numeric_limits<float>::infinity();
  float min_abs_dy = std::numeric_limits<float>::infinity();
  float min_abs_dz = std::numeric_limits<float>::infinity();

  for (auto const& t : tms) {
    // Sanity: how close do TMS starts sit to the plane we compare at?
    float const abs_tms_plane_dz = std::fabs(t.start_pos[2] - tms_z_plane);
    if (abs_tms_plane_dz < min_abs_dz) min_abs_dz = abs_tms_plane_dz;

    float best_trans = std::numeric_limits<float>::infinity();
    float best_dx = 0.f, best_dy = 0.f;

    for (auto const& n : ndlar) {
      auto const proj = project_lar_to_tms_plane(n);
      if (std::isnan(proj[0]))
        continue;

      float dx = t.start_pos[0] - proj[0];
      float dy = t.start_pos[1] - proj[1];
      float trans = std::sqrt(dx * dx + dy * dy);

      if (trans < best_trans) {
        best_trans = trans;
        best_dx = dx;
        best_dy = dy;
      }
    }

    if (best_trans < min_best) min_best = best_trans;
    if (best_trans > max_best) max_best = best_trans;

    float adx = std::fabs(best_dx);
    float ady = std::fabs(best_dy);
    if (adx < min_abs_dx) min_abs_dx = adx;
    if (ady < min_abs_dy) min_abs_dy = ady;

    if (best_trans < max_dist)
      ++n_matches;
  }

  out[2] = static_cast<float>(n_matches);
  out[3] = min_best;
  out[4] = max_best;
  out[5] = min_abs_dx;
  out[6] = min_abs_dy;
  out[7] = min_abs_dz;

  return out;
}

PHLEX_REGISTER_ALGORITHMS(m, config)
{
  auto const layer = config.get<std::string>("layer");
  auto const max_dist = config.get<float>("max_dist");

  m.transform("match_tracks",
              [max_dist](std::vector<Track> const& tms,
                         std::vector<Track> const& ndlar) {
                return match_tracks_summary(tms, ndlar, max_dist);
              },
              concurrency::unlimited)
    .input_family("tracks_tms"_in(layer), "tracks_ndlar"_in(layer))
    .output_products("match_summary");
}
