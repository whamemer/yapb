//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#pragma once

// analyze finish steps bitmask
namespace bot {

enum class AnalyzeFinish : int32_t {
  OptimizeNodes = ystl::bit (0),
  CleanPaths = ystl::bit (1),
  MarkCamps = ystl::bit (3),
  All = 11 // optimize, clean and camps
};
YSTL_ENABLE_ENUM_FLAGS (AnalyzeFinish);

// removes the "useless" connections of a single node, based on pod-bot mm from kwo
class ConnectionCleaner final : public ystl::NonCopyable {
public:
  struct Link {
    int slot {}; // index into path::links
    int target {}; // node this link points to
    float distance {};
    float bearing {}; // direction relative to the shortest link, in [0, 360) range
  };

private:
  Graph &graph_;
  Path &path_;
  const int node_index_ {};

  ystl::FixedArray<Link, kMaxNodeLinks> links_ {};

  int count_ {};
  int removed_ {};

  // slot of the last angularly-isolated link found by the pair pass, checked by the seam pair pass
  int isolated_slot_ { kInvalidNodeIndex };

public:
  ConnectionCleaner (Graph &owner, int index) : graph_ (owner), path_ (owner.paths_[index]), node_index_ (index) {}
  ~ConnectionCleaner () = default;

  friend struct AnalyzeHook;

  // gather the valid links of the node
  void Collect ();

  // sort paths from the closest node to the farest away one
  void SortByDistance ();

  // compute bearings from closest node, then sort by angle
  void ComputeBearings ();

  // run triplet, pair and seam passes
  void Run ();

  bool Empty () const {
    return count_ == 0;
  }

  int RemovedCount () const {
    return removed_;
  }

private:
  // leave alone ladder connections and don't remove jump connections
  bool IsProtected (const Link &link) const;

  void RemoveAt (int pos);

  // two-hop alternate route, removals keep reachability by induction
  bool HasAlternateRoute (int from, int to, int skip_slot) const;

  // remove link and reciprocal non-jump links pointing back
  bool RemoveConnection (const char *own_code, const char *recip_code, int pos);

  // drop middle link inside 80 degree cone when it detours
  bool InspectTriplet (int pos);

  // two consecutive links within a 40 degrees cone, the longer one is a detour
  bool InspectPair (int pos);

  // for the pair wrapping around the 0/360 seam
  void InspectSeamPair ();
};

// next code is based on cs-ebot implementation, devised by efedursun125
class GraphAnalyze : public ystl::Singleton<GraphAnalyze> {
public:
  // staged finish states, heavy steps are sliced across frames
  enum class FinishStage {
    Idle,
    Optimize,
    Clear,
    Verify,
    Camps,
    Finalize
  };

public:
  GraphAnalyze () = default;
  ~GraphAnalyze () = default;

private:
  ystl::CountdownTimer update_timer_ {}; // initial delay before analysis
  ystl::CountdownTimer quiet_timer_ {}; // settles the flood before finish
  ystl::Stopwatch slice_ {}; // real-time frame budget

  FinishStage finish_stage_ { FinishStage::Idle }; // staged finish position
  int opt_pass_ {}; // optimizer iterations done
  int camp_cursor_ {}; // camp sweep resume position
  int verify_cursor_ {}; // link check resume position
  int verify_removed_ {}; // links the check took out
  int verify_unflagged_ {}; // links that were marked for a jump and are walked
  int verify_crouch_ {}; // links that only a crouching player walks (kept, the nodes on both ends are marked to duck)
  int verify_bridged_ {}; // walkable links made between the parts the check cut apart, in place of the removed ones
  int verify_jumped_ {}; // links a player does not walk but jumps, they take the mark of a jump

  // the removed links the check put back as the only way, by the places of their ends (the repair renumbers the nodes): the repair may make
  // a walkable way round later, and the link is taken out again then
  struct RestoredLink {
    ystl::Vector from {};
    ystl::Vector to {};
  };
  ystl::Array<RestoredLink> verify_restored_ {};
  int walk_calls_ {}; // the walks of the search that bridges two pieces of the graph by a route made of steps, the budget of the repair
  int verify_before_ {}; // nodes that were connected before the check
  ystl::Array<Path> verify_backup_ {}; // the graph before the check, put back when the check breaks it
  int camps_marked_ {}; // camp spots placed this run
  ystl::Array<bool> camp_forward_ {}, camp_backward_ {}; // frozen health for camp sweep

  ystl::String report_ {}; // the lines the analysis printed (seeds, link check, bridges, repair), saved next to the graph for yb dodreport

  // the batch: the maps analyzed one after another (the analysis starts by itself when a map has no graph, and needs no player)
  ystl::Array<ystl::String> batch_maps_ {};
  size_t batch_at_ {}; // the map of the list the server is on
  bool batch_force_ {}; // the graphs that exist are erased and made again
  int batch_done_ {}, batch_skipped_ {};

  bool basics_created_ {}; // basics nodes were created?
  bool is_crouch_ {}; // is node to be created as crouch ?
  bool is_analyzing_ {}; // we're in analyzing ?
  bool is_analyzed_ {}; // current node is analyzed
  bool expanded_nodes_[kMaxNodes] {}; // all nodes expanded ?
  bool optimized_nodes_[kMaxNodes] {}; // all nodes optimized ?

public:
  friend struct AnalyzeHook;

  // start analysis process
  void Start ();

  // update analysis process
  void Update ();

  // suspend analysis
  void Suspend ();

  // writes the lines of the analysis to <map>.analysis.txt in the folder of the graphs and ends the copying of the output
  void SaveReport ();

  // standalone self-repair: merge duplicates, clear dead links, relink islands, refresh radius
  bool Repair ();

  // the batch: starts with a change of the level to the first map, the level initialization asks BatchOnLevel before the graph is loaded and BatchAfterLevel after it,
  // the end of the analysis of a map moves on to the next one
  void BatchStart (const ystl::Array<ystl::String> &maps, bool force);
  void BatchOnLevel ();
  void BatchAfterLevel ();
  void BatchNext ();

  bool IsBatch () const {
    return !batch_maps_.empty ();
  }

private:
  // real-time budget remaining in this frame
  bool SliceLeft () const;

  // resolved finish bitmask, accepts numbers and names
  static int FinishFlags ();

  // flood with nodes
  void Flood (const ystl::Vector &pos, const ystl::Vector &next, float range);

  // day of defeat: flood up the stairs of the buildings (a walk of a standing player), the flood above goes up through the open air only
  void FloodClimb (int from, const ystl::Vector &next, float range);

  // one budgeted camp sweep chunk, true when complete
  bool MarkCampsSlice ();

  // enter staged finish
  void BeginFinish ();

  // frozen sweep state for the camp stage
  void EnterCamps ();

  // one budgeted finish chunk
  void RunFinishSlice ();

  // single optimizer iteration, false when passes settle
  bool OptimizeSlice ();

  // optimizer passes (cs-ebot WaypointOptimizer)
  void BypassNode (int index);
  bool PassRemoveCollinear ();
  bool PassRemoveDuplicates ();
  bool PassRemoveUnconnected ();

  // link helpers: never evict existing links, never break jump topology
  bool HasFreeLinkSlot (int index) const;
  bool HasJumpLink (int index) const;
  bool LinkHasJump (int from, int to) const;
  bool LinkNodes (int from, int to);

  // connection importance used by the optimizer
  float NodeImportance (int index) const;

  // checks if mid lies on the from->to segment within tolerance
  bool IsCollinear (int from, int mid, int to, float tolerance) const;

  // cleanup bad nodes
  void Cleanup ();

  // connectivity repair: relink islands, erase leftovers (true when graph passes sanity)
  bool RepairConnectivity ();
  void BridgeAuthorRoutes ();
  void VerifyNodeLinks (int index);
  int RestoreNeededLinks ();
  int DropSpareRestored ();
  bool BridgeByWalk (const ystl::Array<int> &starts, int to);
  int CountConnected () const;

  // per-class sanity failure counts, mirrors checkNodes verdict
  void LogSanityBreakdown ();

  // stage statistics for analysis debugging (nodes/links/connectivity)
  void LogGraphStats (const char *stage);

  // show overlay message about analyzing
  void DisplayOverlayMessage () const;

public:
  // node should be created as crouch
  bool IsCrouch () const {
    return is_crouch_;
  }

  // is currently analyzing ?
  bool IsAnalyzing () const {
    return is_analyzing_;
  }

  // current graph is analyzed graph ?
  bool IsAnalyzed () const {
    return is_analyzed_;
  }

  // mark as optimized
  void MarkOptimized (const int index) {
    if (index >= 0 && index < kMaxNodes) {
      optimized_nodes_[index] = true;
    }
  }
};

// expose global
YSTL_EXPOSE_GLOBAL_SINGLETON (GraphAnalyze, analyzer);

} // namespace bot
