// Track-matching workflow: TMS (ROOT) + ND-LAr (HDF5) spill-aligned plumbing PoC
//
// Usage:
//   export PHLEX_PLUGIN_PATH=${PWD}/build:${PHLEX_PLUGIN_PATH}
//   phlex -c track-match-workflow.jsonnet
//
// Adjust starting_number to the spill you want to process.
// Set total > 1 to process multiple spills in one run.
{
  driver: {
    cpp: 'generate_layers',
    layers: {
      // NOTE: the spill id is interpreted as TMS Reco_Tree.SpillNo and ND-LAr trigger.id.
      spill: { parent: 'job', total: 1, starting_number: 1 },
    },
  },

  sources: {
    tms_tracks: {
      cpp: 'tms_tracks_source',
      layer: 'spill',
      path: '/pnfs/dune/persistent/physicsgroups/dunendsim/abooth/nd-production/MicroProdN4p1/run-tms-reco/MicroProdN4p1_NDComplex_FHC.tmsreco.full/TMSRECO/0002000/0002400/MicroProdN4p1_NDComplex_FHC.tmsreco.full.0002459.TMSRECO.root',  // <-- set to your TMS file
    },

    ndlar_tracks: {
      cpp: 'ndlar_tracks_source',
      layer: 'spill',
      path: '/pnfs/dune/persistent/physicsgroups/dunendsim/abooth/nd-production/MicroProdN4p1/run-mlreco/MicroProdN4p1_NDComplex_FHC.spine.full/MLRECO_SPINE/0002000/0002500/MicroProdN4p1_NDComplex_FHC.spine.full.0002500.MLRECO_SPINE.hdf5',  // <-- set to your ND-LAr DLP HDF5 file
      // NOTE: provider interprets id.number() as *trigger.id* (ND_CAFMaker convention).
    },
  },

  modules: {
    matcher: {
      cpp: 'track_matcher',
      layer: 'spill',
      max_dist: 1000.0,  // cm — generous for initial testing
    },

    output: {
      cpp: 'form_module',
      products: ['match_summary'],
    },
  },
}
