#include "phlex/configuration.hpp"
#include "phlex/model/data_cell_index.hpp"
#include "phlex/source.hpp"

#include "track_types.h"

#include <string>
#include <vector>

#include <TFile.h>
#include <TTree.h>

using namespace phlex;

// Read all tracks from Reco_Tree entries whose SpillNo == target_spill.
// Multiple entries can share a SpillNo (different time slices), so we
// scan the full tree and collect every track we find for that spill.
static std::vector<Track> read_tms_tracks(std::string const& path,
                                          int target_spill)
{
  std::vector<Track> tracks;

  TFile file(path.c_str(), "READ");
  if (file.IsZombie())
    throw std::runtime_error("tms_tracks_source: cannot open " + path);

  auto* tree = file.Get<TTree>("Reco_Tree");
  if (!tree)
    throw std::runtime_error("tms_tracks_source: no Reco_Tree in " + path);

  // Branch variables — mirrors Reco_Tree.h layout
  Int_t SpillNo = 0;
  Int_t nTracks = 0;
  Float_t StartPos[5][3] = {};
  Float_t EndPos[5][3] = {};
  Float_t StartDirection[5][3] = {};
  Float_t EndDirection[5][3] = {};
  Float_t Length_3D[5] = {};

  tree->SetBranchAddress("SpillNo", &SpillNo);
  tree->SetBranchAddress("nTracks", &nTracks);
  tree->SetBranchAddress("StartPos", StartPos);
  tree->SetBranchAddress("EndPos", EndPos);
  tree->SetBranchAddress("StartDirection", StartDirection);
  tree->SetBranchAddress("EndDirection", EndDirection);
  tree->SetBranchAddress("Length_3D", Length_3D);

  int next_id = 0;
  Long64_t const n_entries = tree->GetEntries();

  for (Long64_t entry = 0; entry < n_entries; ++entry) {
    tree->GetEntry(entry);
    if (SpillNo != target_spill)
      continue;

    for (int t = 0; t < nTracks && t < 5; ++t) {
      Track trk;
      trk.id = next_id++;
      // TMS Reco_Tree uses mm; ND-LAr is cm. Convert TMS to cm here.
      constexpr float mm_to_cm = 0.1f;
      for (int i = 0; i < 3; ++i) {
        trk.start_pos[i] = mm_to_cm * StartPos[t][i];
        trk.end_pos[i] = mm_to_cm * EndPos[t][i];
        trk.start_dir[i] = StartDirection[t][i];
        trk.end_dir[i] = EndDirection[t][i];
      }
      trk.length_3d = mm_to_cm * Length_3D[t];
      tracks.push_back(trk);
    }
  }

  return tracks;
}

PHLEX_REGISTER_PROVIDERS(m, config)
{
  auto const layer = config.get<std::string>("layer");
  auto const path = config.get<std::string>("path");

  m.provide("provide_tms_tracks",
            [path](data_cell_index const& id) -> std::vector<Track> {
              return read_tms_tracks(path, id.number());
            })
    .output_product("tracks_tms"_in(layer));
}
