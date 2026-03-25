#include "phlex/configuration.hpp"
#include "phlex/model/data_cell_index.hpp"
#include "phlex/source.hpp"

#include "track_types.h"

#include "ndlar_h5/NDLArDLPH5DatasetReader.h"
#include "ndlar_h5/DLP_h5_classes.h"

#include <stdexcept>
#include <string>
#include <typeindex>
#include <unordered_map>
#include <vector>

using namespace phlex;

// ND-LAr provider: reads DLP ML-reco HDF5 summary files.
//
// Phlex is spill-aware: the driver generates spill ids via data_cell_index::number().
// For the DLP HDF5 format, the natural indexing is by the row index in the `events`
// dataset, but ND_CAFMaker's convention is to use `trigger.id` as the external key.
//
// This source therefore interprets id.number() as *trigger.id* and maps it to the
// corresponding `events` row index/indices.
namespace {

struct NdlarH5Cache
{
  std::shared_ptr<cafmaker::NDLArDLPH5DatasetReader> reader;
  // trigger.id -> list of entry indices (rows in the `events` dataset)
  std::unordered_map<long, std::vector<long>> spill_to_entries;
};

static NdlarH5Cache build_cache(std::string const& path)
{
  using cafmaker::types::dlp::Event;
  using cafmaker::types::dlp::Particle;
  using cafmaker::types::dlp::Trigger;

  NdlarH5Cache cache;
  cache.reader = std::make_shared<cafmaker::NDLArDLPH5DatasetReader>(
    path,
    std::unordered_map<std::type_index, std::string>{
      {std::type_index(typeid(Particle)), "reco_particles"},
      {std::type_index(typeid(Trigger)), "trigger"},
      {std::type_index(typeid(Event)), "events"},
    });

  // Load all triggers once and build the mapping.
  // The trigger dataset is 1:1 with events rows, so we keep an explicit `entry_idx` counter.
  auto const triggers = cache.reader->GetProducts<Trigger>(-1);
  long entry_idx = 0;
  for (auto const& tr : triggers) {
    cache.spill_to_entries[static_cast<long>(tr.id)].push_back(entry_idx);
    ++entry_idx;
  }

  return cache;
}

static std::vector<Track> read_ndlar_tracks_for_spill(NdlarH5Cache const& cache,
                                                      long spill_id)
{
  using cafmaker::types::dlp::Particle;
  using cafmaker::types::dlp::Shape;

  auto it = cache.spill_to_entries.find(spill_id);
  if (it == cache.spill_to_entries.end())
    return {};

  std::vector<Track> out;
  int next_id = 0;

  for (long entry_idx : it->second) {
    auto const particles = cache.reader->GetProducts<Particle>(entry_idx);

    // Reserve pessimistically; we'll only keep track-shaped particles.
    out.reserve(out.size() + particles.size());

    for (auto const& p : particles) {
      if (p.shape != Shape::kTrack)
        continue;

      Track trk;
      trk.id = next_id++;

      for (int i = 0; i < 3; ++i) {
        trk.start_pos[i] = p.start_point[i];
        trk.end_pos[i] = p.end_point[i];
        trk.start_dir[i] = p.start_dir[i];
        trk.end_dir[i] = p.end_dir[i];
      }

      trk.length_3d = p.length;
      out.push_back(trk);
    }
  }

  return out;
}

} // namespace

PHLEX_REGISTER_PROVIDERS(m, config)
{
  auto const layer = config.get<std::string>("layer");
  auto const path = config.get<std::string>("path");

  // Build a cache at module init time so we don't re-open/scan the H5 file per spill.
  auto cache = std::make_shared<NdlarH5Cache>(build_cache(path));

  m.provide("provide_ndlar_tracks",
            [cache](data_cell_index const& id) -> std::vector<Track> {
              return read_ndlar_tracks_for_spill(*cache, id.number());
            })
    .output_product("tracks_ndlar"_in(layer));
}
