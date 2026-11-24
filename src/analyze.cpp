//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

void ConnectionCleaner::Collect () {
  for (int i = 0; i < kMaxNodeLinks; ++i) {
    const auto &link = path_.links[i];

    if (!graph_.Exists (link.index) || link.index == node_index_) {
      continue;
    }
    links_[count_++] = { i, link.index, static_cast<float> (link.distance), 0.0f };
  }
}

void ConnectionCleaner::SortByDistance () {
  ystl::bubble_sort (links_.data (), static_cast<size_t> (count_), [] (const Link &a, const Link &b) {
    return a.distance < b.distance;
  });
}

void ConnectionCleaner::ComputeBearings () {
  const float reference = (graph_.paths_[links_[0].target].origin - path_.origin).angles ().y;

  for (int i = 0; i < count_; ++i) {
    auto &cur = links_[i];

    cur.bearing = (graph_.paths_[cur.target].origin - path_.origin).angles ().y - reference;

    if (cur.bearing < 0.0f) {
      cur.bearing += 360.0f;
    }
  }

  ystl::bubble_sort (links_.data (), static_cast<size_t> (count_), [] (const Link &a, const Link &b) {
    return a.bearing < b.bearing;
  });
}

bool ConnectionCleaner::IsProtected (const Link &link) const {
  return (has_flag (path_.flags, NodeFlag::Ladder) && has_flag (graph_.paths_[link.target].flags, NodeFlag::Ladder)) ||
         has_flag (path_.links[link.slot].flags, PathFlag::Jump);
}

void ConnectionCleaner::RemoveAt (int pos) {
  for (int i = pos; i < count_ - 1; ++i) {
    links_[i] = links_[i + 1];
  }
  --count_;
}

bool ConnectionCleaner::HasAlternateRoute (int from, int to, int skip_slot) const {
  const auto &from_links = graph_.paths_[from].links;

  for (int s = 0; s < kMaxNodeLinks; ++s) {
    const int mid = from_links[s].index;

    if (s == skip_slot || mid == kInvalidNodeIndex || mid == from) {
      continue;
    }

    // parallel link is a one-hop alternate route by itself
    if (mid == to || graph_.IsConnected (mid, to)) {
      return true;
    }
  }
  return false;
}

bool ConnectionCleaner::RemoveConnection (const char *own_code, const char *recip_code, int pos) {
  const Link &link = links_[pos];

  // veto bridge removal, target must stay reachable without this link
  if (!HasAlternateRoute (node_index_, link.target, link.slot)) {
    return false;
  }

  // disconnect bots once before mutating the graph
  bots.DisconnectAll ();

  graph_.Msg (own_code, node_index_, link.target);
  graph_.UnassignPath (node_index_, link.slot);
  ++removed_;

  for (int j = 0; j < kMaxNodeLinks; ++j) {
    const auto &back = graph_.paths_[link.target].links[j];

    if (back.index == node_index_ && !has_flag (back.flags, PathFlag::Jump)) {
      // keep back-links that are bridges the other way
      if (!HasAlternateRoute (link.target, node_index_, j)) {
        continue;
      }
      graph_.Msg (recip_code, link.target, node_index_);
      graph_.UnassignPath (link.target, j);
      ++removed_;
    }
  }
  RemoveAt (pos);
  return true;
}

bool ConnectionCleaner::InspectTriplet (int pos) {
  const auto &cur = links_[pos], &prev = links_[pos - 1], &prev2 = links_[pos - 2];

  if (cur.bearing - prev2.bearing >= 80.0f || IsProtected (prev)) {
    return false;
  }

  if ((cur.distance + prev2.distance) * 1.1f / 2.0f < prev.distance) {
    return RemoveConnection (
      "Removing a useless (P.0.1) connection from index = %d to %d.", "Removing a useless (P.0.2) connection from index = %d to %d.", pos - 1);
  }
  return false;
}

bool ConnectionCleaner::InspectPair (int pos) {
  const auto &cur = links_[pos], &prev = links_[pos - 1];

  if (cur.bearing - prev.bearing >= 40.0f) {
    isolated_slot_ = cur.slot; // remember for the seam pair pass
    return false;
  }

  if (prev.distance < cur.distance * 1.1f) {
    if (!IsProtected (cur)) {
      return RemoveConnection (
        "Removing a useless (P.2.1) connection from index = %d to %d.", "Removing a useless (P.2.2) connection from index = %d to %d.", pos);
    }
    return false;
  }

  if (cur.distance < prev.distance * 1.1f && !IsProtected (prev)) {
    return RemoveConnection (
      "Removing a useless (P.2.3) connection from index = %d to %d.", "Removing a useless (P.2.4) connection from index = %d to %d.", pos - 1);
  }
  return false;
}

void ConnectionCleaner::InspectSeamPair () {
  const auto *found = ystl::find_if (links_.data (), static_cast<size_t> (count_), [this] (const Link &link) {
    return link.slot == isolated_slot_;
  });
  int pos = found != nullptr ? static_cast<int> (found - links_.data ()) : -1;

  if (pos < 0) {
    return; // the remembered link was already removed by the pair pass
  }
  const auto &isolated = links_[pos];

  if (isolated.bearing - links_[0].bearing < 40.0f || 360.0f - isolated.bearing - links_[0].bearing < 40.0f) {
    if (isolated.distance * 1.1f < links_[0].distance) {
      if (!IsProtected (links_[0])) {
        RemoveConnection (
          "Removing a useless (P.3.1) connection from index = %d to %d.", "Removing a useless (P.3.2) connection from index = %d to %d.", 0);
      }
    }
    else if (links_[0].distance * 1.1f < isolated.distance && !IsProtected (isolated)) {
      RemoveConnection (
        "Removing a useless (P.3.3) connection from index = %d to %d.", "Removing a useless (P.3.4) connection from index = %d to %d.", pos);
    }
  }
}

void ConnectionCleaner::Run () {
  for (int i = 2; i < count_;) {
    if (!InspectTriplet (i)) {
      ++i;
    }
  }

  for (int i = 1; i < count_;) {
    if (!InspectPair (i)) {
      ++i;
    }
  }
  InspectSeamPair ();
}

void GraphAnalyze::Start () {
  if (is_analyzing_) {
    return;
  }

  // start analyzer in few seconds after level initialized
  if (cv_graph_analyze_auto_start) {
    update_timer_.start (3.0f);
    quiet_timer_.invalidate ();
    basics_created_ = false;

    // fresh staged finish state
    finish_stage_ = FinishStage::Idle;
    opt_pass_ = 0;
    camp_cursor_ = 0;
    camps_marked_ = 0;
    camp_forward_.clear ();
    camp_backward_.clear ();

    // set as we're analyzing
    is_analyzing_ = true;

    // the walls the game takes away later are no walls for the graph (the planner closes the links through them while they stand)
    gates.Collect ();
    gates.OpenForAnalysis ();

    // the lines the analysis prints are kept for the report of the map (they scroll away in the console)
    report_.clear ();
    ctrl.SetCapture (&report_);

    // silence all graph messages
    graph.SetMessageSilence (true);

    // set all nodes as not expanded
    ystl::fill (expanded_nodes_, false);

    // set all nodes as not optimized
    ystl::fill (optimized_nodes_, false);
    ctrl.Msg ("Starting map analysis.");
  }
  else {
    update_timer_.invalidate ();
  }
}

void GraphAnalyze::SaveReport () {
  ctrl.SetCapture (nullptr);

  if (report_.empty ()) {
    return;
  }
  ystl::File file {};

  file.open (ystl::strings.join_path (bstor.GetRunningPath (), folders.data, folders.graph,
               ystl::strings.format ("%s.analysis.txt", ystl::String (game.GetMapName ()).lowercase ().chars ())), "wt");

  if (!file) {
    return;
  }
  file.puts ("The lines of the analysis of %s (YaPB %s), %d nodes:\n", game.GetMapName (), product.version, graph.Length ());
  file.puts (report_.chars ());

  report_.clear ();
}

void GraphAnalyze::BatchStart (const ystl::Array<ystl::String> &maps, bool force) {
  if (maps.empty () || is_analyzing_) {
    return;
  }
  batch_maps_.clear ();
  batch_maps_.extend (maps);

  batch_at_ = 0;
  batch_force_ = force;
  batch_done_ = batch_skipped_ = 0;

  ctrl.Msg ("Batch analysis of %d maps%s, %s first.", batch_maps_.size<int> (), force ? " (the graphs that exist are made again)" : " (the maps that have a graph are skipped)",
    batch_maps_[0].chars ());

  game.ServerCommand ("changelevel %s", batch_maps_[0].chars ());
}

void GraphAnalyze::BatchOnLevel () {
  if (!IsBatch ()) {
    return;
  }

  // the level is not the one of the list: somebody changed it, the batch is left
  if (batch_at_ >= batch_maps_.size () || strcmp (ystl::String (game.GetMapName ()).lowercase ().chars (), batch_maps_[batch_at_].chars ()) != 0) {
    ctrl.Msg ("Batch analysis stopped: the level is not %s any more (%d analyzed, %d skipped).", batch_at_ < batch_maps_.size () ? batch_maps_[batch_at_].chars () : "the next one",
      batch_done_, batch_skipped_);
    batch_maps_.clear ();

    return;
  }

  // the graph made before is erased, the level initialization does not find it and the analysis starts
  if (batch_force_) {
    bstor.UnlinkFromDisk (false, true);
  }
}

void GraphAnalyze::BatchAfterLevel () {
  // the graph is there and nothing is being analyzed: this map is done
  if (IsBatch () && !is_analyzing_) {
    ++batch_skipped_;

    ctrl.Msg ("Batch analysis: %s has a graph already, skipped.", batch_maps_[batch_at_].chars ());
    BatchNext ();
  }
}

void GraphAnalyze::BatchNext () {
  if (!IsBatch ()) {
    return;
  }
  ++batch_at_;

  if (batch_at_ >= batch_maps_.size ()) {
    ctrl.Msg ("Batch analysis finished: %d analyzed, %d skipped.", batch_done_, batch_skipped_);
    batch_maps_.clear ();

    return;
  }
  ctrl.Msg ("Batch analysis: map %d of %d, %s next.", static_cast<int> (batch_at_ + 1), batch_maps_.size<int> (), batch_maps_[batch_at_].chars ());

  game.ServerCommand ("changelevel %s", batch_maps_[batch_at_].chars ());
}

bool GraphAnalyze::SliceLeft () const {
  return slice_.elapsed_ms () < static_cast<double> (cv_graph_analyze_slice_ms.As<float> ());
}

int GraphAnalyze::FinishFlags () {
  ystl::String text { cv_graph_analyze_on_finish.As<ystl::StringRef> () };
  text.trim ();

  // plain number keeps working as before
  if (!text.empty () && text.find_first_of ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") == ystl::String::InvalidIndex) {
    return text.as<int> () & ystl::to_underlying (AnalyzeFinish::All);
  }
  int flags = 0;
  ystl::String token {};

  // comma/space/plus/pipe separated names
  for (size_t i = 0; i <= text.size (); ++i) {
    const char ch = i < text.size () ? text[i] : ',';

    if (ch != ',' && ch != ' ' && ch != '+' && ch != '|' && ch != '\t') {
      token += ch;
      continue;
    }
    token.trim ();

    if (!token.empty ()) {
      token.lowercase ();

      if (token == "optimize") {
        flags |= ystl::to_underlying (AnalyzeFinish::OptimizeNodes);
      }
      else if (token == "clean") {
        flags |= ystl::to_underlying (AnalyzeFinish::CleanPaths);
      }
      else if (token == "camps") {
        flags |= ystl::to_underlying (AnalyzeFinish::MarkCamps);
      }
      else if (token == "all") {
        flags = ystl::to_underlying (AnalyzeFinish::All);
      }
      else if (token == "none") {
        flags = 0;
      }
      else if (token[0] >= '0' && token[0] <= '9') {
        flags |= token.as<int> () & ystl::to_underlying (AnalyzeFinish::All);
      }
      else {
        static bool warned = false; // typo floods every frame otherwise

        if (!warned) {
          warned = true;
          ctrl.Msg ("Unknown analyze finish flag '%s'.", token.chars ());
        }
      }
    }
    token.clear ();
  }
  return flags & ystl::to_underlying (AnalyzeFinish::All);
}

void GraphAnalyze::Update () {
  if (!update_timer_.started () || !is_analyzing_) {
    return;
  }

  if (!update_timer_.elapsed ()) {
    return; // initial delay only
  }

  // circuit breaker, never pile work onto a lagging server
  constexpr float kLagCutoffSeconds = 0.1f;

  if (globals->frametime > kLagCutoffSeconds) {
    return;
  }

  // staged finish runs on the same budget
  if (finish_stage_ != FinishStage::Idle) {
    RunFinishSlice ();
    return;
  }
  slice_.start ();
  DisplayOverlayMessage ();

  // add basic nodes
  if (!basics_created_) {
    graph.SeedBasicNodes ();
    basics_created_ = true;
  }
  const int length_at_start = graph.Length ();
  bool expanded = false;

  for (int i = 0; i < graph.Length () && i < kMaxNodes; ++i) {
    if (!SliceLeft ()) {
      return; // out of budget, resume next frame
    }

    if (!graph.Exists (i) || expanded_nodes_[i]) {
      continue;
    }
    expanded_nodes_[i] = true;
    expanded = true;

    // the graph of the places of the annotation only (the waypoints of Sturmbot, set by hand): the nodes are not spread over the map, they
    // are linked the way Sturmbot does it, every pair in reach that a player walks, walks off down or jumps (the nearest ones first, a node
    // has eight links)
    if (!cv_graph_analyze_flood) {
      const auto &origin = graph[i].origin;

      for (const auto other : graph.GetNearestInRadius (320.0f, origin, 24)) {
        if (other == i || !graph.Exists (other) || graph.IsConnected (i, other) || !HasFreeLinkSlot (i)) {
          continue;
        }
        const auto &to = graph[other].origin;
        const float distance = origin.distance (to);

        if (graph.IsWalkable (origin, to) || (to.z < origin.z - 18.0f && graph.IsWalkableDrop (origin, to)) || graph.IsWalkableClimb (origin, to)) {
          graph.AddPath (i, other, distance);
        }
        else if (graph.IsNodeReacheableWithJump (origin, to)) {
          graph.AddPath (i, other, distance);
          graph.FlagJumpLink (i, other);
        }
      }
      continue;
    }
    auto pos = graph[i].origin;
    const auto range = cv_graph_analyze_distance.As<float> ();

    const ystl::Vector directions[] = {
      { range,  0.0f,   0.0f   },
      { -range, 0.0f,   0.0f   },
      { 0.0f,   range,  0.0f   },
      { 0.0f,   -range, 0.0f   },
      { range,  range,  0.0f   },
      { -range, range,  0.0f   },
      { range,  -range, 0.0f   },
      { -range, -range, 0.0f   },
      { range,  0.0f,   128.0f },
      { -range, 0.0f,   128.0f },
      { 0.0f,   range,  128.0f },
      { 0.0f,   -range, 128.0f },
      { range,  range,  128.0f },
      { -range, range,  128.0f },
      { range,  -range, 128.0f },
      { -range, -range, 128.0f },
    };

    for (const auto &direction : directions) {
      Flood (pos, pos + direction, range);
    }

    // the stairs inside the buildings are blocked by the step ahead and by the ceiling above, the flood does not see them
    for (int k = 0; k < 8; ++k) {
      FloodClimb (i, pos + directions[k], range);
    }
  }

  // full scan without progress means the flood settled
  if (expanded || graph.Length () != length_at_start) {
    quiet_timer_.invalidate ();
  }
  else {
    if (!quiet_timer_.started ()) {
      quiet_timer_.start (2.0f);
    }

    if (quiet_timer_.elapsed ()) {
      BeginFinish ();
    }
  }
}

void GraphAnalyze::Suspend () {
  gates.CloseAfterAnalysis ();

  update_timer_.start (kInfiniteDistance);
  is_analyzing_ = false;
  ctrl.SetCapture (nullptr);
  is_analyzed_ = false;
  basics_created_ = false;

  // drop staged finish state
  finish_stage_ = FinishStage::Idle;
  opt_pass_ = 0;
  camp_cursor_ = 0;
  camps_marked_ = 0;
  verify_cursor_ = 0;
  verify_removed_ = 0;
  verify_backup_.clear ();
  quiet_timer_.invalidate ();
  camp_forward_.clear ();
  camp_backward_.clear ();
}

void GraphAnalyze::BeginFinish () {
  // optimizer disabled means raw flood output, skip passes and cleanup
  if (!has_flag (FinishFlags (), AnalyzeFinish::OptimizeNodes)) {
    EnterCamps ();
    return;
  }
  ystl::fill (optimized_nodes_, false);
  LogGraphStats ("pre-passes");

  opt_pass_ = 0;
  finish_stage_ = FinishStage::Optimize;
}

void GraphAnalyze::EnterCamps () {
  camp_cursor_ = 0;
  camps_marked_ = 0;

  // frozen health for the sweep, flags only accumulate below
  if (has_flag (FinishFlags (), AnalyzeFinish::MarkCamps)) {
    graph.ComputeReachability (camp_forward_, camp_backward_);
  }
  finish_stage_ = FinishStage::Camps;
}

void GraphAnalyze::RunFinishSlice () {
  slice_.start ();
  DisplayOverlayMessage ();

  switch (finish_stage_) {
  case FinishStage::Optimize:
    while (SliceLeft ()) {
      if (!OptimizeSlice ()) {
        // passes settled, atomic tail of the optimize phase
        LogGraphStats ("post-passes");
        Cleanup ();

        LogGraphStats ("post-cleanup");

        finish_stage_ = FinishStage::Clear;
        break;
      }
    }
    break;

  case FinishStage::Clear: {
    // clear phase only rewires links, full restore is exact
    ystl::Array<Path> links_backup {};
    const bool guarded = links_backup.extend (graph.paths_);

    // strict regression check, pre-clear state may already be broken
    auto reached_count = [] () {
      ystl::Array<bool> forward {};
      graph.ComputeForwardReachability (forward);

      int reached = 0;
      const auto n = graph.Length ();

      for (int i = 0; i < n; ++i) {
        if (forward[i]) {
          ++reached;
        }
      }
      return reached;
    };
    const int reached_before = guarded ? reached_count () : 0;

    if (has_flag (FinishFlags (), AnalyzeFinish::CleanPaths)) {
      for (auto i = 0; i < graph.Length (); ++i) {
        graph.ClearConnections (i);
      }
    }

    // revert mass disconnection, dense graph beats shattered one
    if (guarded && reached_count () < reached_before) {
      graph.paths_.clear ();
      graph.paths_.extend (links_backup);

      ctrl.Debug ("[analyze] clear phase broke connectivity, reverted.");
    }
    LogGraphStats ("post-clear");

    // day of defeat: every link is checked for a standing player before the camps are marked
    verify_cursor_ = 0;
    verify_removed_ = 0;
    verify_unflagged_ = 0;
    verify_crouch_ = 0;
    verify_bridged_ = 0;
    verify_jumped_ = 0;
    verify_restored_.clear ();
    verify_before_ = CountConnected ();

    verify_backup_.clear ();
    verify_backup_.extend (graph.paths_);

    finish_stage_ = FinishStage::Verify;
    break;
  }

  case FinishStage::Verify:
    while (SliceLeft ()) {
      if (verify_cursor_ >= graph.Length ()) {
        int connected = CountConnected ();
        int restored = 0;

        // the check must not break the graph: the links that cut corners go, the rest has to stay as connected as it was; the removed links that are the only way between
        // parts of the graph are put back (and only they), the whole check is undone only when that does not help
        if (connected < verify_before_ && verify_removed_ > 0) {
          restored = RestoreNeededLinks ();
          connected = CountConnected ();
        }

        if (connected + ystl::max (5, verify_before_ / 50) < verify_before_) {
          graph.paths_.clear ();
          graph.paths_.extend (verify_backup_);

          ctrl.Msg ("Link check: %d links that a player cannot walk were found, but taking them out leaves %d nodes connected of %d (%d put back), the graph is kept as it was (%d links are walked crouching).",
            verify_removed_, connected, verify_before_, restored, verify_crouch_);
        }
        else {
          ctrl.Msg ("Link check: %d links that a player can neither walk nor jump were found, %d walkable links are made in their place, %d of them are put back as the only way "
                    "between parts of the graph, %d are taken out (%d nodes connected of %d), %d links lost the mark of a jump (a player walks them), %d links took it (a player "
                    "jumps them), %d links are walked crouching.",
            verify_removed_, verify_bridged_, restored, verify_removed_ - restored, connected, verify_before_, verify_unflagged_, verify_jumped_, verify_crouch_);
        }
        verify_backup_.clear ();
        EnterCamps ();

        break;
      }
      VerifyNodeLinks (verify_cursor_++);
    }
    break;

  case FinishStage::Camps:
    if (MarkCampsSlice ()) {
      finish_stage_ = FinishStage::Finalize;
    }
    break;

  case FinishStage::Finalize: {
    is_analyzed_ = true;
    is_analyzing_ = false;
    update_timer_.invalidate ();

    // un-silence all graph messages
    graph.SetMessageSilence (false);

    ctrl.Msg ("Completed map analysis. Total nodes: %d.", graph.Length ());

    // auto save bots graph
    if (cv_graph_analyze_auto_save) {
      // never persist a graph that fails sanity, repair first
      if (!RepairConnectivity ()) {
        LogSanityBreakdown ();
        ctrl.Msg ("Graph failed sanity check after repair. Results NOT saved.");

        analyzer.Suspend (); // drop analysis state, stale flags must not leak

        // restore last good graph from disk, probe first so a miss never re-arms analysis
        bool restored = false;

        {
          ystl::MemFile probe (bstor.BuildPath (StorageFile::Graph, true));

          if (probe) {
            probe.close ();
            restored = graph.LoadGraphData ();
          }
        }

        if (restored) {
          cv_quota.Revert (); // bots play the restored graph
        }
        // else honest empty state, quota stays dead until a graph appears
      }
      else {
        const int dropped = DropSpareRestored ();

        if (dropped > 0) {
          ctrl.Msg ("Link check: %d of the links put back are taken out again, the repair made a walkable way round them.", dropped);
        }

        if (!graph.SaveGraphData ()) {
          ctrl.Msg ("Can't save analyzed graph. Internal error.");
        }
        else if (!graph.LoadGraphData ()) {
          ctrl.Msg ("Can't load analyzed graph. Internal error.");
        }
        else {
          vistab.StartRebuild ();
          ctrl.EnableDrawModels (false);

          cv_quota.Revert ();
        }
      }
    }
    finish_stage_ = FinishStage::Idle;

    // the walls of the gates stand again
    gates.CloseAfterAnalysis ();
    ctrl.Msg ("Gates: %d walls the game takes away later, %d links of the graph go through them.", gates.Count (), gates.ClosedLinks ());

    // the lines of the analysis stay with the graph (yb dodreport prints them)
    SaveReport ();

    // the batch goes on to the next map
    if (IsBatch ()) {
      ++batch_done_;
      BatchNext ();
    }
    break;
  }

  case FinishStage::Idle:
    break;
  }
}

// single optimizer iteration, passes rescan cleanly after mutations
bool GraphAnalyze::OptimizeSlice () {
  if (graph.Length () == 0 || opt_pass_ >= 10) {
    return false;
  }
  ++opt_pass_;

  if (PassRemoveCollinear ()) {
    return true;
  }

  if (PassRemoveDuplicates ()) {
    return true;
  }
  return PassRemoveUnconnected ();
}

void GraphAnalyze::LogGraphStats (const char *stage) {
  if (!ctrl.IsDebug ()) {
    return;
  }
  const auto count = graph.Length ();

  int links = 0;
  int no_outgoing = 0;
  int bypassed = 0;

  for (int i = 0; i < count && i < kMaxNodes; ++i) {
    if (optimized_nodes_[i]) {
      ++bypassed;
    }

    bool outgoing = false;

    for (const auto &link : graph.paths_[i].links) {
      if (link.index != kInvalidNodeIndex && link.index != i && graph.Exists (link.index)) {
        ++links;
        outgoing = true;
      }
    }

    if (!outgoing) {
      ++no_outgoing;
    }
  }
  int reached = 0;

  if (count > 0) {
    ystl::Array<bool> forward {};
    graph.ComputeForwardReachability (forward);

    for (int i = 0; i < count && i < static_cast<int> (forward.size ()); ++i) {
      if (forward[i]) {
        ++reached;
      }
    }
  }
  ctrl.Debug ("[analyze] %s: nodes=%d links=%d noOutgoing=%d bypassed=%d reachedFrom0=%d", stage, count, links, no_outgoing, bypassed, reached);
}

float GraphAnalyze::NodeImportance (int index) const {
  if (!graph.Exists (index)) {
    return 0.0f;
  }
  const auto &path = graph[index];
  float importance = 1.0f;

  const int connections = static_cast<int> (ystl::count_if (path.links, [&] (const auto &link) {
    return link.index != kInvalidNodeIndex && graph.Exists (link.index) && link.index != index;
  }));
  importance += static_cast<float> (connections) * 2.0f;

  if (has_flag (path.flags, NodeFlag::Goal)) {
    importance += 1000.0f;
  }
  if (has_flag (path.flags, NodeFlag::Ladder)) {
    importance += 500.0f;
  }
  if (has_flag (path.flags, NodeFlag::Camp)) {
    importance += 300.0f;
  }
  if (has_flag (path.flags, NodeFlag::Button)) {
    importance += 250.0f;
  }

  for (int i = 0; i < graph.Length (); ++i) {
    if (i == index) {
      continue;
    }
    if (ystl::find_if (graph[i].links, [&] (const auto &link) {
          return link.index == index;
        }) != nullptr) {
      importance += 1.5f;
    }
  }
  return importance;
}

bool GraphAnalyze::IsCollinear (int from_idx, int mid_idx, int to_idx, float tolerance) const {
  if (!graph.Exists (from_idx) || !graph.Exists (mid_idx) || !graph.Exists (to_idx)) {
    return false;
  }

  const ystl::Vector &from = graph[from_idx].origin;
  const ystl::Vector line = graph[to_idx].origin - from;

  const float line_len_sq = line.length_sq ();

  if (line_len_sq < 1.0f) {
    return false;
  }
  const ystl::Vector &mid = graph[mid_idx].origin;
  const ystl::Vector to_mid = mid - from;

  const float t = to_mid.dot (line) / line_len_sq;

  if (t < 0.0f || t > 1.0f) {
    return false;
  }
  return (mid - (from + line * t)).length () < tolerance;
}

void GraphAnalyze::BypassNode (int index) {
  if (!graph.Exists (index)) {
    return;
  }

  // remember where the node we're about to drop can go
  ystl::Array<int> outgoing {};

  for (const auto &link : graph[index].links) {
    if (graph.Exists (link.index) && link.index != index && !optimized_nodes_[link.index]) {
      outgoing.emplace (link.index);
    }
  }

  // rewire every node that points here straight to those destinations
  for (int i = 0; i < graph.Length (); ++i) {
    if (i == index) {
      continue;
    }
    bool incoming = false;

    for (auto &link : graph[i].links) {
      if (link.index == index) {
        incoming = true;
        link.index = kInvalidNodeIndex;
        link.distance = 0;
        link.flags = 0;
        link.velocity.clear ();
        break;
      }
    }

    if (!incoming) {
      continue;
    }

    for (const auto &dest : outgoing) {
      if (dest == i) {
        continue;
      }
      LinkNodes (i, dest);
    }
  }

  // neutralize the node itself, so cleanup () removes it
  graph[index].flags = 0;

  for (auto &link : graph[index].links) {
    link.index = kInvalidNodeIndex;
    link.distance = 0;
    link.flags = 0;
    link.velocity.clear ();
  }
}

bool GraphAnalyze::PassRemoveCollinear () {
  constexpr float kCollinearTolerance = 32.0f;
  constexpr auto kProtected = NodeFlag::Goal | NodeFlag::Ladder | NodeFlag::Camp | NodeFlag::Button;

  for (int i = 0; i < graph.Length (); ++i) {
    if (i == 0 || optimized_nodes_[i] || has_flag (graph[i].flags, kProtected)) {
      continue; // node 0 is the root of all traversals, never bypass it
    }

    for (int from = 0; from < graph.Length (); ++from) {
      if (from == i || optimized_nodes_[from]) {
        continue;
      }
      const bool has_from = ystl::find_if (graph[from].links, [&] (const auto &link) {
        return link.index == i;
      }) != nullptr;

      if (!has_from) {
        continue;
      }
      bool collinear = false;

      for (const auto &link : graph[i].links) {
        const int to = link.index;

        if (!graph.Exists (to) || to == from || to == i || optimized_nodes_[to]) {
          continue;
        }

        // never bypass jump topology, and only bypass walkable shortcuts
        if (LinkHasJump (from, i) || LinkHasJump (i, to)) {
          continue;
        }

        if (IsCollinear (from, i, to, kCollinearTolerance) && graph.IsWalkable (graph[from].origin, graph[to].origin)) {
          collinear = true;
          break;
        }
      }

      if (collinear) {
        BypassNode (i);
        optimized_nodes_[i] = true;
        return true;
      }
    }
  }
  return false;
}

bool GraphAnalyze::PassRemoveDuplicates () {
  constexpr float kDuplicateDistance = 128.0f * 0.3f;
  constexpr auto kProtected = NodeFlag::Goal | NodeFlag::Ladder | NodeFlag::Camp | NodeFlag::Button;

  for (int i = 0; i < graph.Length (); ++i) {
    if (i == 0 || optimized_nodes_[i] || has_flag (graph[i].flags, kProtected) || HasJumpLink (i)) {
      continue; // node 0 is the root of all traversals, never bypass it
    }

    for (int j = i + 1; j < graph.Length (); ++j) {
      if (j == 0 || optimized_nodes_[j] || has_flag (graph[j].flags, kProtected) || HasJumpLink (j) ||
          graph[i].origin.distance (graph[j].origin) >= kDuplicateDistance) {
        continue;
      }
      const float importance_i = NodeImportance (i);
      const float importance_j = NodeImportance (j);

      const int to_remove = importance_i < importance_j ? i : j;
      const int to_keep = importance_i < importance_j ? j : i;

      // inherit the outgoing links of the node we're removing
      for (const auto &link : graph[to_remove].links) {
        if (graph.Exists (link.index) && link.index != to_remove && link.index != to_keep && !optimized_nodes_[link.index]) {
          LinkNodes (to_keep, link.index);
        }
      }

      BypassNode (to_remove);
      optimized_nodes_[to_remove] = true;
      return true;
    }
  }
  return false;
}

bool GraphAnalyze::PassRemoveUnconnected () {
  constexpr auto kProtected = NodeFlag::Goal;

  for (int i = 0; i < graph.Length (); ++i) {
    if (i == 0 || optimized_nodes_[i] || has_flag (graph[i].flags, kProtected)) {
      continue; // node 0 is the root of all traversals, never erase it silently
    }

    const int outgoing = static_cast<int> (ystl::count_if (graph[i].links, [&] (const auto &link) {
      return graph.Exists (link.index) && link.index != i;
    }));

    if (outgoing > 0) {
      continue;
    }
    bool incoming = false;

    for (int j = 0; j < graph.Length () && !incoming; ++j) {
      if (j == i || optimized_nodes_[j]) {
        continue;
      }
      incoming = ystl::find_if (graph[j].links, [&] (const auto &link) {
        return link.index == i;
      }) != nullptr;
    }

    if (!incoming) {
      BypassNode (i);
      optimized_nodes_[i] = true;
      return true;
    }
  }
  return false;
}

bool GraphAnalyze::HasFreeLinkSlot (int index) const {
  if (!graph.Exists (index)) {
    return false;
  }
  return ystl::find_if (graph[index].links, [] (const auto &link) {
    return link.index == kInvalidNodeIndex;
  }) != nullptr;
}

bool GraphAnalyze::HasJumpLink (int index) const {
  if (!graph.Exists (index)) {
    return false;
  }

  if (ystl::find_if (graph[index].links, [] (const auto &link) {
        return link.index != kInvalidNodeIndex && has_flag (link.flags, PathFlag::Jump);
      }) != nullptr) {
    return true;
  }

  for (int i = 0; i < graph.Length (); ++i) {
    if (i == index) {
      continue;
    }

    if (ystl::find_if (graph[i].links, [&] (const auto &link) {
          return link.index == index && has_flag (link.flags, PathFlag::Jump);
        }) != nullptr) {
      return true;
    }
  }
  return false;
}

bool GraphAnalyze::LinkHasJump (int from, int to) const {
  if (!graph.Exists (from) || !graph.Exists (to)) {
    return false;
  }
  const auto *jump = ystl::find_if (graph[from].links, [&] (const auto &link) {
    return link.index == to;
  });
  return jump != nullptr && has_flag (jump->flags, PathFlag::Jump);
}

bool GraphAnalyze::LinkNodes (int from, int to) {
  if (!graph.Exists (from) || !graph.Exists (to) || from == to) {
    return false;
  }

  // same semantics as cs-ebot AddPathConnection: only use a free slot,
  // never evict a good link to make room for a bypass one
  if (graph.IsConnected (from, to) || !HasFreeLinkSlot (from)) {
    return graph.IsConnected (from, to);
  }
  graph.AddPath (from, to, graph[from].origin.distance (graph[to].origin));
  return graph.IsConnected (from, to);
}

void GraphAnalyze::Cleanup () {
  // walk backwards, so erasing a node does not shift the ones below it
  for (int i = graph.Length () - 1; i >= 0; --i) {
    int connections = 0;
    bool deleted = false;

    for (const auto &link : graph[i].links) {
      if (link.index != kInvalidNodeIndex) {
        if (link.index < 0 || link.index >= graph.Length () || link.index == i) {
          graph.Erase (i);
          deleted = true;
          break;
        }
        ++connections;
      }
    }

    if (!deleted && !connections && !graph.IsConnected (i)) {
      graph.Erase (i);
    }
  }
}

void GraphAnalyze::LogSanityBreakdown () {
  constexpr int kMaxSamples = 8; // indices printed per class, counts are exact

  const auto n = graph.Length ();

  if (n < 1) {
    ctrl.Msg ("Sanity breakdown: graph is empty.");
    return;
  }
  ystl::Array<bool> forward {}, backward {};
  graph.ComputeReachability (forward, backward);

  int bad_number = 0, dangling = 0, self_link = 0, isolated = 0, camp_end = 0, fwd_bad = 0, bwd_bad = 0;
  ystl::Array<int> bad_number_at {}, dangling_at {}, self_link_at {}, isolated_at {}, camp_end_at {}, fwd_bad_at {}, bwd_bad_at {};

  // single sampler, caps stored indices but keeps exact counts
  auto sample = [] (ystl::Array<int> &at, int &count, int index) {
    ++count;

    if (at.size () < static_cast<size_t> (kMaxSamples)) {
      at.push (index);
    }
  };

  for (int i = 0; i < n; ++i) {
    if (!graph.Exists (i)) {
      continue;
    }
    const auto &path = graph[i];

    if (path.number != i) {
      sample (bad_number_at, bad_number, i);
    }
    bool outgoing = false;

    for (const auto &link : path.links) {
      if (link.index == kInvalidNodeIndex) {
        continue;
      }

      if (link.index == i) {
        sample (self_link_at, self_link, i);
      }
      else if (!graph.Exists (link.index)) {
        sample (dangling_at, dangling, i);
      }
      else {
        outgoing = true;
      }
    }

    if (!outgoing && !graph.IsConnected (i)) {
      sample (isolated_at, isolated, i);
    }

    if (has_flag (path.flags, NodeFlag::Camp) && path.end.empty ()) {
      sample (camp_end_at, camp_end, i);
    }
  }

  for (int i = 0; i < n; ++i) {
    if (!graph.Exists (i)) {
      continue;
    }

    if (!forward[i]) {
      sample (fwd_bad_at, fwd_bad, i);
    }

    if (!backward[i]) {
      sample (bwd_bad_at, bwd_bad, i);
    }
  }

  // one line per non-zero class, samples listed after the count
  auto report = [] (ystl::StringRef name, int count, const ystl::Array<int> &at) {
    if (count < 1) {
      return;
    }
    ystl::String samples {};

    for (size_t k = 0; k < at.size (); ++k) {
      samples.appendf ("%s%d", k > 0 ? ", " : "", at[k]);
    }

    if (samples.empty ()) {
      ctrl.Msg ("Sanity breakdown: %s: %d.", name.chars (), count);
    }
    else {
      ctrl.Msg ("Sanity breakdown: %s: %d (e.g. %s).", name.chars (), count, samples.chars ());
    }
  };

  report ("misnumbered", bad_number, bad_number_at);
  report ("dangling links", dangling, dangling_at);
  report ("self links", self_link, self_link_at);
  report ("isolated", isolated, isolated_at);
  report ("camp w/o end", camp_end, camp_end_at);
  report ("unreachable from 0", fwd_bad, fwd_bad_at);
  report ("cannot reach 0", bwd_bad, bwd_bad_at);
}

void GraphAnalyze::BridgeAuthorRoutes () {
  // day of defeat: the places the author of the annotation of the map walked are walkable, and the analysis has not joined all of them with the rest of the map; the pieces of the
  // graph those places belong to are joined here when a player can walk (or jump up) from one place to the other
  const int n = graph.Length ();

  if (n < kMaxNodeLinks) {
    return;
  }
  ystl::Array<int> seeds {};
  ystl::Array<bool> taken {};

  for (int i = 0; i < n; ++i) {
    taken.push (false);
  }

  for (const auto &spot : dod::Spots ()) {
    if (spot.node >= 0 && spot.node < n && !taken[static_cast<size_t> (spot.node)]) {
      taken[static_cast<size_t> (spot.node)] = true;
      seeds.push (spot.node);
    }
  }

  // the pieces of the graph, a link in any direction joins two nodes
  ystl::Array<int> piece {};

  for (int i = 0; i < n; ++i) {
    piece.push (i);
  }

  auto find = [&] (int x) {
    while (piece[static_cast<size_t> (x)] != x) {
      piece[static_cast<size_t> (x)] = piece[static_cast<size_t> (piece[static_cast<size_t> (x)])];
      x = piece[static_cast<size_t> (x)];
    }
    return x;
  };

  for (int i = 0; i < n; ++i) {
    for (const auto &link : graph[i].links) {
      if (graph.Exists (link.index)) {
        piece[static_cast<size_t> (find (i))] = find (link.index);
      }
    }
  }

  // a node of the dense grid has all its slots busy: the longest walking link goes, the neighbours around keep it connected
  auto make_slot = [&] (int index) {
    if (HasFreeLinkSlot (index)) {
      return true;
    }
    auto &path = graph[index];

    int worst = -1, worst_distance = -1;

    for (int k = 0; k < kMaxNodeLinks; ++k) {
      const auto &link = path.links[k];

      if (link.index == kInvalidNodeIndex || has_flag (link.flags, PathFlag::Jump)) {
        continue;
      }

      if (link.distance > worst_distance) {
        worst_distance = link.distance;
        worst = k;
      }
    }

    if (worst < 0) {
      return false;
    }
    path.links[worst].index = kInvalidNodeIndex;
    path.links[worst].distance = 0;
    path.links[worst].flags = 0;
    path.links[worst].velocity.clear ();

    return true;
  };
  int pieces = 0;

  for (int i = 0; i < n; ++i) {
    pieces += find (i) == i;
  }
  // the biggest piece is the rest of the map, the places in the other pieces look for a way to it
  ystl::Array<int> sizes {};

  for (int i = 0; i < n; ++i) {
    sizes.push (0);
  }
  int biggest = 0;

  for (int i = 0; i < n; ++i) {
    const int root_index = find (i);

    if (++sizes[static_cast<size_t> (root_index)] > sizes[static_cast<size_t> (biggest)]) {
      biggest = root_index;
    }
  }
  int examined = 0, walked = 0, jumped = 0, failed = 0;

  constexpr int kPartners = 12; // the nearest nodes of other pieces tried for a place

  for (const int seed : seeds) {
    if (find (seed) == find (biggest)) {
      continue;
    }

    struct Partner {
      float distance;
      int node;
    } partners[kPartners] {};
    int count = 0;

    const auto o1 = graph[seed].origin;

    for (int m = 0; m < n; ++m) {
      if (find (m) == find (seed)) {
        continue;
      }
      const float distance = o1.distance (graph[m].origin);

      if (distance > 260.0f || ystl::abs (o1.z - graph[m].origin.z) > 110.0f) {
        continue;
      }
      int at = count;

      while (at > 0 && partners[at - 1].distance > distance) {
        --at;
      }

      if (at >= kPartners) {
        continue;
      }

      for (int k = ystl::min (count, kPartners - 1); k > at; --k) {
        partners[k] = partners[k - 1];
      }
      partners[at] = { distance, m };

      if (count < kPartners) {
        ++count;
      }
    }

    for (int p = 0; p < count; ++p) {
      const int other = partners[p].node;

      if (find (seed) == find (other)) {
        continue;
      }
      const auto o2 = graph[other].origin;
      const float distance = partners[p].distance;

      ++examined;

      if (graph.IsWalkable (o1, o2) && graph.IsWalkable (o2, o1) && make_slot (seed) && make_slot (other)) {
        graph.AddPath (seed, other, distance);
        graph.AddPath (other, seed, distance);

        piece[static_cast<size_t> (find (seed))] = find (other);
        ++walked;

        break;
      }
      const int low = o1.z <= o2.z ? seed : other;
      const int high = low == seed ? other : seed;

      // a jump up, and the way back down
      if (graph.IsNodeReacheableWithJump (graph[low].origin, graph[high].origin) && make_slot (low)) {
        graph.AddPath (low, high, distance);
        graph.FlagJumpLink (low, high);

        if ((graph.IsWalkable (graph[high].origin, graph[low].origin) || graph.IsWalkableDrop (graph[high].origin, graph[low].origin)) && make_slot (high)) {
          graph.AddPath (high, low, distance);
        }
        piece[static_cast<size_t> (find (seed))] = find (other);
        ++jumped;

        break;
      }
      ++failed;
    }
  }
  ctrl.Msg ("Annotation bridges: %d places of the annotation in %d pieces of the graph, %d pairs of different pieces within reach, %d joined by a walk, %d by a jump, %d could not be joined.",
    seeds.size<int> (), pieces, examined, walked, jumped, failed);
}

int GraphAnalyze::RestoreNeededLinks () {
  // the link check took out the links a standing player cannot walk; some of them are the only way between two parts of the graph (a ledge, a gap the way is made across),
  // and without them the part is cut off from the rest. Those are put back, nothing else: the main part (the largest strongly connected piece) is found, and a removed link
  // goes back when it leads out of the part that is reachable from the main one to a node that is not (or from a node that cannot reach the main one into the part that can);
  // the shortest links first, and the reach is carried on from the node it brought in, so one link is put back for a cut-off part, not one for each of its nodes
  const int n = graph.Length ();

  if (n < 2 || verify_backup_.size () != graph.paths_.size ()) {
    return 0;
  }

  struct Removed {
    int from {};
    int slot {};
    int to {};
    int length {};
    bool done {};
  };
  ystl::Array<Removed> removed {};

  for (int i = 0; i < n; ++i) {
    for (int k = 0; k < kMaxNodeLinks; ++k) {
      const auto &old = verify_backup_[static_cast<size_t> (i)].links[k];

      if (old.index != kInvalidNodeIndex && graph.paths_[static_cast<size_t> (i)].links[k].index == kInvalidNodeIndex && graph.Exists (old.index)) {
        removed.push (Removed { i, k, old.index, old.distance, false });
      }
    }
  }

  if (removed.empty ()) {
    return 0;
  }

  // the shortest first (insertion sort: a few hundred links)
  for (size_t i = 1; i < removed.size (); ++i) {
    const Removed item = removed[i];

    size_t at = i;

    while (at > 0 && removed[at - 1].length > item.length) {
      removed[at] = removed[at - 1];
      --at;
    }
    removed[at] = item;
  }

  int restored = 0;

  ystl::Array<int> queue {};
  queue.resize (static_cast<size_t> (n));

  // the reach of the graph before the check: a bridge goes only to a node that had a way in or out then (not into the spawn the players walk out of and do not come back to)
  ystl::Array<bool> was_forward {}, was_backward {};
  {
    ystl::Array<Path> checked {};
    checked.extend (graph.paths_);

    graph.paths_.clear ();
    graph.paths_.extend (verify_backup_);
    graph.ComputeReachability (was_forward, was_backward);

    graph.paths_.clear ();
    graph.paths_.extend (checked);
  }

  for (int round = 0; round < 6; ++round) {
    const int root = graph.MainRoot ();

    if (!graph.Exists (root)) {
      break;
    }
    ystl::Array<bool> forward {}, backward {};

    forward.resize (static_cast<size_t> (n));
    backward.resize (static_cast<size_t> (n));

    ystl::fill (forward, false);
    ystl::fill (backward, false);

    // the incoming links of the graph as it is now (the links put back during the round are kept in "extra")
    ystl::Array<int> in_start {}, in_list {}, in_fill {};

    in_start.resize (static_cast<size_t> (n) + 1);
    ystl::fill (in_start, 0);

    for (int i = 0; i < n; ++i) {
      for (const auto &link : graph.paths_[static_cast<size_t> (i)].links) {
        if (graph.Exists (link.index)) {
          ++in_start[static_cast<size_t> (link.index) + 1];
        }
      }
    }

    for (int i = 0; i < n; ++i) {
      in_start[static_cast<size_t> (i) + 1] += in_start[static_cast<size_t> (i)];
    }
    in_list.resize (static_cast<size_t> (in_start[static_cast<size_t> (n)]) + 1);
    in_fill.resize (static_cast<size_t> (n));

    for (int i = 0; i < n; ++i) {
      in_fill[static_cast<size_t> (i)] = in_start[static_cast<size_t> (i)];
    }

    for (int i = 0; i < n; ++i) {
      for (const auto &link : graph.paths_[static_cast<size_t> (i)].links) {
        if (graph.Exists (link.index)) {
          in_list[static_cast<size_t> (in_fill[static_cast<size_t> (link.index)]++)] = i;
        }
      }
    }

    struct Extra {
      int from {};
      int to {};
    };
    ystl::Array<Extra> extra {};

    auto extend_forward = [&] (int start) {
      int head = 0, tail = 0;

      queue[static_cast<size_t> (tail++)] = start;

      while (head < tail) {
        const int u = queue[static_cast<size_t> (head++)];

        for (const auto &link : graph.paths_[static_cast<size_t> (u)].links) {
          if (graph.Exists (link.index) && !forward[static_cast<size_t> (link.index)]) {
            forward[static_cast<size_t> (link.index)] = true;
            queue[static_cast<size_t> (tail++)] = link.index;
          }
        }
      }
    };

    auto extend_backward = [&] (int start) {
      int head = 0, tail = 0;

      queue[static_cast<size_t> (tail++)] = start;

      while (head < tail) {
        const int u = queue[static_cast<size_t> (head++)];

        for (int p = in_start[static_cast<size_t> (u)]; p < in_start[static_cast<size_t> (u) + 1]; ++p) {
          const int from = in_list[static_cast<size_t> (p)];

          if (!backward[static_cast<size_t> (from)]) {
            backward[static_cast<size_t> (from)] = true;
            queue[static_cast<size_t> (tail++)] = from;
          }
        }

        for (const auto &link : extra) {
          if (link.to == u && !backward[static_cast<size_t> (link.from)]) {
            backward[static_cast<size_t> (link.from)] = true;
            queue[static_cast<size_t> (tail++)] = link.from;
          }
        }
      }
    };
    forward[static_cast<size_t> (root)] = true;
    extend_forward (root);

    backward[static_cast<size_t> (root)] = true;
    extend_backward (root);

    bool progress = false;

    // a walkable link between the part the main one reaches and a node it does not is looked for first, the removed link goes back only where none is found: the wall
    // at the point 881 of dod_charlie was put back as the only way onto the upper floor, and a flat step of 98 units beside it had no link (the bots stood at the wall)
    auto walkable = [] (const ystl::Vector &a, const ystl::Vector &b) {
      return graph.IsWalkable (a, b) || (b.z < a.z - 18.0f && graph.IsWalkableDrop (a, b));
    };

    // the closest nodes of a side round a node, six at most (the walk is tried on them, the closest first); a difference of the height counts
    // three times, the floor under a ledge is close in a straight line and was all the three first ones at the wall of dod_charlie
    constexpr int kTries = 6;

    auto closest = [&] (int at, const ystl::Array<bool> &side, int (&best)[kTries]) {
      constexpr float kReach = 144.0f;
      float dist[kTries] {};

      for (int k = 0; k < kTries; ++k) {
        dist[k] = kReach * kReach;
        best[k] = kInvalidNodeIndex;
      }

      for (int i = 0; i < n; ++i) {
        if (i == at || !side[static_cast<size_t> (i)] || !graph.Exists (i)) {
          continue;
        }
        const auto delta = graph[i].origin - graph[at].origin;
        const float d = delta.x * delta.x + delta.y * delta.y + ystl::sqrf (delta.z * 3.0f);

        for (int k = 0; k < kTries; ++k) {
          if (d < dist[k]) {
            for (int m = kTries - 1; m > k; --m) {
              dist[m] = dist[m - 1];
              best[m] = best[m - 1];
            }
            dist[k] = d;
            best[k] = i;
            break;
          }
        }
      }
    };

    for (int b = 0; b < n; ++b) {
      if (!graph.Exists (b)) {
        continue;
      }
      int best[kTries] {};

      if (!forward[static_cast<size_t> (b)] && was_forward[static_cast<size_t> (b)]) {
        closest (b, forward, best);

        for (const int a : best) {
          if (a != kInvalidNodeIndex && !graph.IsConnected (a, b) && walkable (graph[a].origin, graph[b].origin) && LinkNodes (a, b)) {
            ++verify_bridged_;
            progress = true;

            extra.push (Extra { a, b });
            forward[static_cast<size_t> (b)] = true;
            extend_forward (b);

            break;
          }
        }
      }

      if (!backward[static_cast<size_t> (b)] && was_backward[static_cast<size_t> (b)]) {
        closest (b, backward, best);

        for (const int a : best) {
          if (a != kInvalidNodeIndex && !graph.IsConnected (b, a) && walkable (graph[b].origin, graph[a].origin) && LinkNodes (b, a)) {
            ++verify_bridged_;
            progress = true;

            extra.push (Extra { b, a });
            backward[static_cast<size_t> (b)] = true;
            extend_backward (b);

            break;
          }
        }
      }
    }

    for (auto &item : removed) {
      if (item.done) {
        continue;
      }

      // the slot of the removed link may hold a bridge made above now
      if (graph.paths_[static_cast<size_t> (item.from)].links[item.slot].index != kInvalidNodeIndex) {
        continue;
      }
      const bool helps_forward = forward[static_cast<size_t> (item.from)] && !forward[static_cast<size_t> (item.to)];
      const bool helps_backward = backward[static_cast<size_t> (item.to)] && !backward[static_cast<size_t> (item.from)];

      if (!helps_forward && !helps_backward) {
        continue;
      }
      graph.paths_[static_cast<size_t> (item.from)].links[item.slot] = verify_backup_[static_cast<size_t> (item.from)].links[item.slot];
      verify_restored_.push (RestoredLink { graph[item.from].origin, graph[item.to].origin });

      item.done = true;
      progress = true;

      ++restored;
      extra.push (Extra { item.from, item.to });

      if (helps_forward) {
        forward[static_cast<size_t> (item.to)] = true;
        extend_forward (item.to);
      }

      if (helps_backward) {
        backward[static_cast<size_t> (item.from)] = true;
        extend_backward (item.from);
      }
    }

    if (!progress) {
      break;
    }
  }
  return restored;
}

int GraphAnalyze::DropSpareRestored () {
  // a link put back as the only way into a part of the graph (a wall at the point 881 of dod_charlie) stays after the repair has made the real
  // way into that part: the bots took the shorter way through the wall and stood at it. Each such link is taken out once more and stays out
  // when the reach of the graph both ways is the same without it
  ystl::Array<bool> forward {}, backward {};

  auto reach = [&] (int &forward_count, int &backward_count) {
    graph.ComputeReachability (forward, backward);

    forward_count = backward_count = 0;

    for (int i = 0; i < graph.Length (); ++i) {
      if (graph.Exists (i)) {
        forward_count += forward[static_cast<size_t> (i)] ? 1 : 0;
        backward_count += backward[static_cast<size_t> (i)] ? 1 : 0;
      }
    }
  };
  auto find = [] (const ystl::Vector &at) {
    for (int i = 0; i < graph.Length (); ++i) {
      if (graph.Exists (i) && graph[i].origin.distance_sq (at) < 1.0f) {
        return i;
      }
    }
    return static_cast<int> (kInvalidNodeIndex);
  };
  int forward_before = 0, backward_before = 0;
  reach (forward_before, backward_before);

  int dropped = 0;

  for (const auto &item : verify_restored_) {
    const int from = find (item.from);
    const int to = find (item.to);

    if (!graph.Exists (from) || !graph.Exists (to)) {
      continue;
    }

    for (auto &link : graph.paths_[static_cast<size_t> (from)].links) {
      if (link.index != to) {
        continue;
      }
      const auto saved = link;

      link.index = kInvalidNodeIndex;
      link.distance = 0;
      link.flags = 0;
      link.velocity.clear ();

      int forward_after = 0, backward_after = 0;
      reach (forward_after, backward_after);

      // the nodes cut off without the link get a walkable link from the closest reached nodes (the ledge next to the wall of dod_charlie
      // had a flat step of 98 units with no link), the link stays out when that gives the reach back
      if (forward_after < forward_before || backward_after < backward_before) {
        ystl::Array<bool> forward_now {}, backward_now {};
        forward_now.extend (forward);
        backward_now.extend (backward);

        for (int b = 0; b < graph.Length (); ++b) {
          if (!graph.Exists (b)) {
            continue;
          }
          const bool lost_in = !forward_now[static_cast<size_t> (b)];
          const bool lost_out = !backward_now[static_cast<size_t> (b)];

          if (!lost_in && !lost_out) {
            continue;
          }

          for (int a = 0; a < graph.Length (); ++a) {
            if (a == b || !graph.Exists (a)) {
              continue;
            }
            const auto delta = graph[a].origin - graph[b].origin;

            if (delta.length2d () > 128.0f || ystl::abs (delta.z) > 40.0f) {
              continue;
            }
            const auto &pa = graph[a].origin;
            const auto &pb = graph[b].origin;

            if (lost_in && forward_now[static_cast<size_t> (a)] && !graph.IsConnected (a, b) && graph.IsWalkable (pa, pb) && LinkNodes (a, b)) {
              ++verify_bridged_;
            }

            if (lost_out && backward_now[static_cast<size_t> (a)] && !graph.IsConnected (b, a) && graph.IsWalkable (pb, pa) && LinkNodes (b, a)) {
              ++verify_bridged_;
            }
          }
        }
        reach (forward_after, backward_after);
      }

      if (forward_after < forward_before || backward_after < backward_before) {
        link = saved;
      }
      else {
        ++dropped;
      }
      break;
    }
  }
  verify_restored_.clear ();
  return dropped;
}

int GraphAnalyze::CountConnected () const {
  // the nodes that are reachable from the main part or lead out to it, the isolated ones are not counted
  ystl::Array<bool> forward {}, backward {};
  graph.ComputeReachability (forward, backward);

  int count = 0;

  for (int i = 0; i < graph.Length (); ++i) {
    count += graph.Exists (i) && (forward[static_cast<size_t> (i)] || backward[static_cast<size_t> (i)]);
  }
  return count;
}

void GraphAnalyze::VerifyNodeLinks (int index) {
  if (!graph.Exists (index)) {
    return;
  }
  auto &path = graph[index];

  // ladders, lifts, buttons and the nodes of the double jump are not walked
  constexpr auto kSpecial = NodeFlag::Ladder | NodeFlag::Lift | NodeFlag::Button;

  // (the foot and the top of a ladder are walked from and to like the floor: the links of the foot of the ladder of the spawn of the axis of dod_charlie
  // went through the wall the ladder is on, they were never checked, and the whole axis stood at the ladder)
  const bool ladder_here = has_flag (path.flags, NodeFlag::Ladder) && !has_flag (path.flags, NodeFlag::Lift | NodeFlag::Button);

  if (has_flag (path.flags, kSpecial) && !ladder_here) {
    return;
  }

  for (auto &link : path.links) {
    if (link.index == kInvalidNodeIndex || !graph.Exists (link.index)) {
      continue;
    }
    ystl::Vector from = path.origin;
    ystl::Vector to = graph[link.index].origin;

    // a ladder node checks its links to the plain nodes only, the climb up and down the ladder is not a walk (the links from the top of the ladder of the
    // well of dod_forest went 60 units down over the rim with the mark of a jump, they were never checked, and the bots stood at the top)
    const bool level = ystl::abs (to.z - from.z) < 40.0f;

    if (ladder_here && has_flag (graph[link.index].flags, kSpecial)) {
      continue;
    }

    // a level link from the floor to the foot or the top of a ladder is walked like the floor
    const bool into_ladder = has_flag (graph[link.index].flags, NodeFlag::Ladder) && !has_flag (graph[link.index].flags, NodeFlag::Lift | NodeFlag::Button) && level;

    // the node of a ladder stands on the plane of the ladder against the wall it is on: the body of a player does not fit there, the walk is checked to a place
    // 20 units off it towards the other end (on the side of the climb it is the floor in front of the ladder, behind the wall it is in the wall)
    auto off_ladder = [] (const ystl::Vector &at, const ystl::Vector &towards) {
      const auto dir = (towards - at).normalize2d ();
      return ystl::Vector { at.x + dir.x * 20.0f, at.y + dir.y * 20.0f, at.z };
    };

    if (ladder_here) {
      from = off_ladder (from, to);
    }
    else if (into_ladder) {
      to = off_ladder (to, from);
    }

    if (has_flag (graph[link.index].flags, kSpecial) && !into_ladder) {
      // a ladder is got on at its foot or at its top, at the level of the node: a link from the floor at the top of a well to the node at
      // its foot (the shaft of dod_forest, 470 units down) was a walk into the hole, the bots stood at the edge
      if (has_flag (graph[link.index].flags, NodeFlag::Ladder) && ystl::abs (to.z - from.z) > 72.0f) {
        link.index = kInvalidNodeIndex;
        link.distance = 0;
        link.flags = 0;
        link.velocity.clear ();

        ++verify_removed_;
      }
      continue;
    }

    if (has_flag (link.flags, PathFlag::Jump)) {
      // the mark of a lip was put on ground a standing player walks (a level floor, a curb, a drop): the bot would hop along it, and a crowd of them hops in a room like rabbits
      // (a drop is walked off too: the bots jumped down from the landing of the house of dod_jagd into the ceiling)
      if (graph.IsWalkable (from, to) || (to.z < from.z - 18.0f && graph.IsWalkableDrop (from, to))) {
        link.flags &= static_cast<uint16_t> (~ystl::to_underlying (PathFlag::Jump));

        ++verify_unflagged_;
        continue;
      }

      // a jump has to be a jump a player makes: the bots stood in front of the leaps of two hundred units and more
      if (graph.IsNodeReacheableWithJump (from, to)) {
        continue;
      }
    }
    else {
      // a door in the way is opened by the bot
      Trace::Result tr {};
      trace.Line (from, to, TraceIgnore::Monsters, nullptr, &tr);

      if (game.IsDoorEntity (tr.hit)) {
        continue;
      }

      if (graph.IsWalkable (from, to)) {
        continue;
      }

      // a step a player does not walk up but jumps (the rim of the fountain of dod_zalec, 40 units): the link takes the mark of a jump, the bot walked into the rim
      // and stood there; a low passage a crouching player walks is left to the duck below
      if (graph.IsNodeReacheableWithJump (from, to) && !graph.IsWalkableCrouching (from, to)) {
        link.flags |= PathFlag::Jump;
        ++verify_jumped_;

        continue;
      }
    }

    // a low passage (a window, a duct, a rail at the height of the head): a player walks it crouching, so the link stays and both of its nodes take the mark that makes the bot duck
    if (graph.IsWalkableCrouching (from, to)) {
      // only the end where a standing player does not fit is marked (the bots walked crouching the whole way out of the spawn of dod_jagd,
      // a node takes the mark for every link through it); a low beam in the middle of the link marks both, the bot is down under it then
      auto fits_standing = [] (const ystl::Vector &at) {
        // (the node of a crouch place stands lower, at the center of a crouching player)
        for (const float up : { 0.0f, 18.0f }) {
          const ystl::Vector probe { at.x, at.y, at.z + up };

          Trace::Result tr {};
          trace.Hull (probe, probe, TraceIgnore::Monsters, human_hull, nullptr, &tr);

          if (!tr.start_solid && !tr.all_solid) {
            return true;
          }
        }
        return false;
      };
      const bool low_from = !fits_standing (from);
      const bool low_to = !fits_standing (to);

      if (low_from || !low_to) {
        path.flags |= NodeFlag::Crouch;
      }

      if (low_to || !low_from) {
        graph[link.index].flags |= NodeFlag::Crouch;
      }
      ++verify_crouch_;
      continue;
    }
    link.index = kInvalidNodeIndex;
    link.distance = 0;
    link.flags = 0;
    link.velocity.clear ();

    ++verify_removed_;
  }
}

bool GraphAnalyze::BridgeByWalk (const ystl::Array<int> &starts, int to) {
  // two pieces of the graph that a standing player walks between along a route that is not a straight line (the stairs of dod_charlie that go up to the platform of the flag, a
  // corner round a wall): the straight walk of the repair stops at the first step that is in the way. A search over standing positions finds the route from any of the start
  // nodes to the goal: a step of 48 units in 12 directions, each proven by the walk of the movement code (the steps up, the drops), the closest to the goal first; the positions of
  // the route become nodes (or join the nodes that are there already), each joined to the next one by the walks that are proven both ways
  constexpr float kStep = 48.0f;
  constexpr int kDirections = 12;
  constexpr int kMaxStates = 400;
  constexpr int kCallsPerSearch = 1400;
  constexpr int kCallsTotal = 9000; // for the whole repair: the walks cost traces

  if (!graph.Exists (to) || starts.empty ()) {
    return false;
  }

  struct State {
    ystl::Vector pos {};
    int parent {};
    float g {};
    float f {};
    bool closed {};
    int node {}; // the node of the graph a start position is (-1 for the others)
  };
  ystl::Array<State> states {};

  const ystl::Vector goal = graph[to].origin;

  for (const auto start : starts) {
    if (graph.Exists (start) && start != to) {
      states.push (State { graph[start].origin, -1, 0.0f, graph[start].origin.distance (goal), false, start });
    }
  }

  if (states.empty ()) {
    return false;
  }

  int calls = 0;
  int found = -1;

  while (found < 0 && calls < kCallsPerSearch && walk_calls_ < kCallsTotal) {
    // the open position with the smallest cost
    int current = -1;

    for (int i = 0; i < states.size<int> (); ++i) {
      if (!states[static_cast<size_t> (i)].closed && (current < 0 || states[static_cast<size_t> (i)].f < states[static_cast<size_t> (current)].f)) {
        current = i;
      }
    }

    if (current < 0) {
      break;
    }
    states[static_cast<size_t> (current)].closed = true;

    const ystl::Vector pos = states[static_cast<size_t> (current)].pos;
    const float travelled = states[static_cast<size_t> (current)].g;

    // close enough: the last walk, to the goal itself
    if (pos.distance2d (goal) <= 160.0f && ystl::abs (pos.z - goal.z) <= 90.0f) {
      ++calls;
      ++walk_calls_;

      if (graph.IsWalkable (pos, goal) || graph.IsWalkableClimb (pos, goal)) {
        found = current;
        break;
      }
    }

    for (int k = 0; k < kDirections && states.size<int> () < kMaxStates; ++k) {
      const float angle = ystl::deg2rad (static_cast<float> (k) * (360.0f / static_cast<float> (kDirections)));
      const ystl::Vector toward { pos.x + ystl::cosf (angle) * kStep, pos.y + ystl::sinf (angle) * kStep, pos.z };

      ystl::Vector end {};

      ++calls;
      ++walk_calls_;

      if (!graph.WalkTowards (pos, toward, end) || end.distance2d (pos) < kStep * 0.6f) {
        continue;
      }
      bool known = false;

      for (const auto &state : states) {
        if (ystl::abs (state.pos.x - end.x) < 20.0f && ystl::abs (state.pos.y - end.y) < 20.0f && ystl::abs (state.pos.z - end.z) < 28.0f) {
          known = true;
          break;
        }
      }

      if (known) {
        continue;
      }
      const float g = travelled + pos.distance (end);

      states.push (State { end, current, g, g + end.distance (goal) * 1.2f, false, kInvalidNodeIndex });
    }
  }

  if (found < 0) {
    return false;
  }

  // Graph::Add makes nodes only while the analysis runs (or with an editor), and the repair is the last step of it, after the flag has been dropped
  struct AnalyzingGuard {
    bool &flag;
    bool old;

    explicit AnalyzingGuard (bool &value) : flag (value), old (value) {
      flag = true;
    }

    ~AnalyzingGuard () {
      flag = old;
    }
  };
  AnalyzingGuard analyzing { is_analyzing_ };

  auto link_walk = [&] (int a, int b) {
    if (a == b || !graph.Exists (a) || !graph.Exists (b)) {
      return;
    }
    const auto pa = graph[a].origin;
    const auto pb = graph[b].origin;

    if (!graph.IsConnected (a, b) && (graph.IsWalkable (pa, pb) || graph.IsWalkableClimb (pa, pb))) {
      graph.AddPath (a, b, pa.distance (pb));
    }

    if (!graph.IsConnected (b, a) && (graph.IsWalkable (pb, pa) || graph.IsWalkableClimb (pb, pa))) {
      graph.AddPath (b, a, pa.distance (pb));
    }
  };

  // the route from the start it began at: the positions after the start itself
  ystl::Array<int> chain {};

  int begin = found;

  while (states[static_cast<size_t> (begin)].parent >= 0) {
    chain.push (begin);
    begin = states[static_cast<size_t> (begin)].parent;
  }
  int previous = states[static_cast<size_t> (begin)].node;

  for (int c = chain.size<int> () - 1; c >= 0; --c) {
    const ystl::Vector pos = states[static_cast<size_t> (chain[static_cast<size_t> (c)])].pos;
    int node = graph.GetNearestNoBuckets (pos, 24.0f);

    if (!graph.Exists (node) || ystl::abs (graph[node].origin.z - pos.z) > 30.0f) {
      const ystl::Vector place { pos.x, pos.y, pos.z + 1.0f };

      graph.Add (NodeAddFlag::Normal, place);
      node = graph.GetNearestNoBuckets (place, 8.0f);
    }
    link_walk (previous, node);

    if (graph.Exists (node)) {
      previous = node;
    }
  }
  link_walk (previous, to);

  // the route counts when its last link is there (a node that could not be made, or a walk that failed the proof the other way round, leaves a gap)
  return graph.IsConnected (previous, to);
}

bool GraphAnalyze::RepairConnectivity () {
  constexpr float kRepairRadius = 250.0f; // same gate as reachability traces use by default
  constexpr int kMaxCandidates = 8; // nearest healthy nodes tried per island node

  constexpr int kMaxRounds = 3; // repaired nodes bridge further islands next round
  constexpr int kMaxTests = 2048; // hard cap on engine traces

  auto n = graph.Length ();

  if (n < kMaxNodeLinks || !graph.Exists (0)) {
    return false;
  }

  // silence per-link chatter, summary is logged once below
  struct SilenceGuard {
    SilenceGuard () {
      graph.SetMessageSilence (true);
    }
    ~SilenceGuard () {
      graph.SetMessageSilence (false);
    }
  };
  SilenceGuard silence {};

  // the places of the author of the annotation join the separate pieces first
  BridgeAuthorRoutes ();

  ystl::Array<bool> forward {}, backward {};
  graph.ComputeReachability (forward, backward);

  // shattered graph is not a few islands, per-node bridging only burns traces
  int healthy = 0;

  for (int x = 0; x < n; ++x) {
    if (graph.Exists (x) && forward[x] && backward[x]) {
      ++healthy;
    }
  }
  const bool catastrophic = healthy * 2 < n;

  int tests = 0;
  int max_tests = kMaxTests;
  int relinked = 0;
  int erased = 0;

  // linkNodes helper refuses eviction, repair must not churn good links
  auto try_link = [&] (int from, int to) -> bool {
    // no trace spent on doomed attempts; in day of defeat the exit of a pocket may evict a long link, a bot that cannot leave its spawn is worse
    if (graph.IsConnected (from, to)) {
      return false;
    }

    if (++tests > max_tests) {
      return false;
    }

    // the walk of a player first (the line of sight of the old check joined the floors and the ledges the link check had taken apart, the bots
    // walked into the walls under them), a walk off an edge down second, a jump arc across gaps last
    if ((graph.IsWalkable (graph[from].origin, graph[to].origin) || graph.IsWalkableDrop (graph[from].origin, graph[to].origin)) && LinkNodes (from, to)) {
      ++relinked;
      return true;
    }

    // day of defeat: the walk of a standing player proves the way where the line from center to center is blocked (a railing, a low sill)
    if (graph.IsWalkable (graph[from].origin, graph[to].origin) || graph.IsWalkableClimb (graph[from].origin, graph[to].origin)) {
      graph.AddPath (from, to, graph[from].origin.distance (graph[to].origin));

      if (graph.IsConnected (from, to)) {
        ++relinked;
        return true;
      }
    }

    // and the walk of a crouching one proves the passage a standing player does not fit in (a window, a duct); the check of the links keeps such a link
    if (graph.IsWalkableCrouching (graph[from].origin, graph[to].origin)) {
      graph.AddPath (from, to, graph[from].origin.distance (graph[to].origin));

      if (graph.IsConnected (from, to)) {
        graph[from].flags |= NodeFlag::Crouch;
        graph[to].flags |= NodeFlag::Crouch;

        ++relinked;
        return true;
      }
    }

    if (graph.IsNodeReacheableWithJump (graph[from].origin, graph[to].origin)) {
      graph.AddPath (from, to, graph[from].origin.distance (graph[to].origin));
      graph.FlagJumpLink (from, to);
      ++relinked;
      return true;
    }
    return false;
  };

  // day of defeat: a piece of the graph the bots cannot get into (or cannot leave) is bridged as a whole, the closest pairs first. The per-node loop below spends its budget on the
  // nodes in the order of their numbers, and the places of the annotation, the nodes most of the pieces are made of, come last: of the pieces a standing player walks into (a link
  // that is just missing) it left up to 308 nodes cut off (dod_flugplatz), 134 on level ground (dod_donner)
  int piece_links = 0;
  int pieces_seen = 0;

  if (!catastrophic) {
    constexpr int kPieceRounds = 4; // the bridged piece brings in the ones behind it
    constexpr int kPieceTries = 40; // pairs tried for a piece
    constexpr int kPiecesPerRound = 40;
    constexpr float kPieceRadius = 320.0f;

    // a hard cap of its own: a try costs some hundreds of traces when it fails
    max_tests = 2400;
    tests = 0;
    walk_calls_ = 0;

    for (int round = 0; round < kPieceRounds; ++round) {
      // the search by walking below adds nodes, the tables are made for the graph as it is now
      n = graph.Length ();

      graph.ComputeReachability (forward, backward);

      // the pieces: the nodes that are not in the main part, joined through the links between them (either way)
      ystl::Array<int> parent {};
      parent.resize (static_cast<size_t> (n));

      for (int i = 0; i < n; ++i) {
        parent[static_cast<size_t> (i)] = i;
      }

      auto find_root = [&] (int a) {
        while (parent[static_cast<size_t> (a)] != a) {
          parent[static_cast<size_t> (a)] = parent[static_cast<size_t> (parent[static_cast<size_t> (a)])];
          a = parent[static_cast<size_t> (a)];
        }
        return a;
      };
      auto healthy_node = [&] (int a) {
        return forward[static_cast<size_t> (a)] && backward[static_cast<size_t> (a)];
      };

      for (int a = 0; a < n; ++a) {
        if (!graph.Exists (a) || healthy_node (a)) {
          continue;
        }

        for (const auto &link : graph[a].links) {
          if (graph.Exists (link.index) && !healthy_node (link.index)) {
            parent[static_cast<size_t> (find_root (a))] = find_root (link.index);
          }
        }
      }
      ystl::Array<int> sizes {};
      sizes.resize (static_cast<size_t> (n));
      ystl::fill (sizes, 0);

      for (int a = 0; a < n; ++a) {
        if (graph.Exists (a) && !healthy_node (a)) {
          ++sizes[static_cast<size_t> (find_root (a))];
        }
      }
      bool progress = false;

      // the nodes a route of steps adds are not in the tables of this round (n stays as it is), the next round has them
      for (int handled = 0; handled < kPiecesPerRound; ++handled) {
        // the biggest piece that is left
        int root = kInvalidNodeIndex;

        for (int a = 0; a < n; ++a) {
          if (sizes[static_cast<size_t> (a)] > 0 && (root == kInvalidNodeIndex || sizes[static_cast<size_t> (a)] > sizes[static_cast<size_t> (root)])) {
            root = a;
          }
        }

        if (root == kInvalidNodeIndex) {
          break;
        }
        sizes[static_cast<size_t> (root)] = 0;

        if (round == 0) {
          ++pieces_seen;
        }
        bool need_in = false, need_out = false;

        struct Pair {
          float distance {};
          int node {};
          int healthy {};
        };
        ystl::Array<Pair> pairs {};

        // a node of a graph made before the seeds were checked can lie inside the geometry (nobody stands there): no bridge is made to it
        auto has_room = [] (const ystl::Vector &origin) {
          Trace::Result tr {};

          trace.Hull (origin, origin, TraceIgnore::Monsters, human_hull, nullptr, &tr);

          if (!tr.start_solid && ystl::fequal (tr.fraction, 1.0f)) {
            return true;
          }
          trace.Hull (origin - ystl::Vector (0.0f, 0.0f, 18.0f), origin - ystl::Vector (0.0f, 0.0f, 18.0f), TraceIgnore::Monsters, head_hull, nullptr, &tr);

          return !tr.start_solid && ystl::fequal (tr.fraction, 1.0f);
        };

        for (int a = 0; a < n; ++a) {
          if (!graph.Exists (a) || healthy_node (a) || find_root (a) != root) {
            continue;
          }
          need_in = need_in || !forward[static_cast<size_t> (a)];
          need_out = need_out || !backward[static_cast<size_t> (a)];

          if (!has_room (graph[a].origin)) {
            continue;
          }
          const auto cands = graph.GetNearestInRadius (kPieceRadius, graph[a].origin, 24);

          for (const auto &cand : cands) {
            if (cand == a || cand >= n || !graph.Exists (cand) || !healthy_node (cand) || ystl::abs (graph[cand].origin.z - graph[a].origin.z) > 120.0f) {
              continue;
            }
            pairs.push (Pair { graph[a].origin.distance (graph[cand].origin), a, cand });
          }
        }

        Pair closest[3] {};
        int closest_count = 0;

        for (int tried = 0; tried < kPieceTries && (need_in || need_out) && tests < max_tests; ++tried) {
          // the closest pair that is left
          int best = -1;

          for (size_t i = 0; i < pairs.size (); ++i) {
            if (pairs[i].node >= 0 && (best < 0 || pairs[i].distance < pairs[static_cast<size_t> (best)].distance)) {
              best = static_cast<int> (i);
            }
          }

          if (best < 0) {
            break;
          }
          const Pair pair = pairs[static_cast<size_t> (best)];
          pairs[static_cast<size_t> (best)].node = -1;

          if (closest_count < 3) {
            closest[closest_count++] = pair;
          }

          // a bridge into the piece is made from the main part, a way out of it from the piece
          if (need_in && try_link (pair.healthy, pair.node)) {
            need_in = false;
            progress = true;

            ++piece_links;
          }

          if (need_out && try_link (pair.node, pair.healthy)) {
            need_out = false;
            progress = true;

            ++piece_links;
          }
        }

        // no pair of the closest ones is walked straight: a route of steps between the closest pairs (the stairs that turn, a corner), made of new nodes
        for (int c = 0; c < closest_count && (need_in || need_out); ++c) {
          if (need_in) {
            // every healthy node round the goal can start the search: the way in may begin 200 units away (the foot of the stairs)
            ystl::Array<int> starts {};

            for (const auto cand : graph.GetNearestInRadius (450.0f, graph[closest[c].node].origin, 64)) {
              if (cand < n && graph.Exists (cand) && healthy_node (cand) && starts.size () < 16) {
                starts.push (cand);
              }
            }

            if (BridgeByWalk (starts, closest[c].node)) {
              need_in = false;
              progress = true;

              ++piece_links;
            }
          }

          if (need_out) {
            ystl::Array<int> starts {};
            starts.push (closest[c].node);

            if (BridgeByWalk (starts, closest[c].healthy)) {
              need_out = false;
              progress = true;

              ++piece_links;
            }
          }
        }
      }

      if (!progress) {
        break;
      }
    }
    max_tests = kMaxTests;
    tests = 0;
  }

  // the nodes the pieces were joined with are part of the graph now
  n = graph.Length ();

  for (int round = 0; round < kMaxRounds && !catastrophic; ++round) {
    graph.ComputeReachability (forward, backward);

    bool progress = false;

    for (int x = 0; x < n; ++x) {
      if (!graph.Exists (x)) {
        continue;
      }
      bool need_fwd = !forward[x], need_bwd = !backward[x];

      if (!need_fwd && !need_bwd) {
        continue;
      }
      const auto cands = graph.GetNearestInRadius (kRepairRadius, graph[x].origin, kMaxCandidates);

      for (const auto &cand : cands) {
        if (tests >= kMaxTests || cand == x || !graph.Exists (cand) || !forward[cand] || !backward[cand]) {
          continue;
        }

        // forward break needs a healthy bridge into x
        if (need_fwd && try_link (cand, x)) {
          need_fwd = false;
          progress = true;
        }

        // backward break needs a healthy bridge out of x
        if (need_bwd && try_link (x, cand)) {
          need_bwd = false;
          progress = true;
        }

        if (!need_fwd && !need_bwd) {
          break;
        }
      }

      if (tests >= kMaxTests) {
        break;
      }
    }

    if (!progress) {
      break;
    }
  }

  // the pieces of the graph the main one has no way to or from (the links and the walls do not join them): a big one is a part of the map of
  // its own, not a stray island (the east half of dod_zalec with both spawns and a point is closed off from the west by the walls of the
  // church until they are blown, and it was erased as smaller than the west), only the small ones are erased
  constexpr int kKeepPiece = 48;

  // a pit: a small piece the bots get into from the main part (the links drop into it) and have no way out of, the bridging above found no walk
  // out; the bots fell into the ditch of dod_forest and stood there the whole round. its nodes are erased with the links into it
  {
    graph.ComputeReachability (forward, backward);

    ystl::Array<int> pit {};
    ystl::Array<bool> seen {};

    seen.resize (static_cast<size_t> (n));
    ystl::fill (seen, false);

    auto trapped = [&] (int x) {
      return graph.Exists (x) && forward[x] && !backward[x];
    };

    for (int x = 0; x < n; ++x) {
      if (!trapped (x) || seen[x]) {
        continue;
      }
      ystl::Array<int> members {};
      ystl::Array<int> stack {};

      stack.push (x);
      seen[x] = true;

      // the links both ways inside the pit
      while (!stack.empty ()) {
        const int a = stack.pop ();
        members.push (a);

        for (const auto &link : graph[a].links) {
          const int b = link.index;

          if (b >= 0 && b < n && trapped (b) && !seen[b]) {
            seen[b] = true;
            stack.push (b);
          }
        }

        for (int b = 0; b < n; ++b) {
          if (seen[b] || !trapped (b)) {
            continue;
          }

          for (const auto &link : graph[b].links) {
            if (link.index == a) {
              seen[b] = true;
              stack.push (b);
              break;
            }
          }
        }
      }

      if (members.size<int> () < kKeepPiece) {
        pit.extend (members);
      }
    }

    if (!pit.empty ()) {
      ystl::sort (pit);

      // walk backwards, so erasing a node does not shift the ones below it
      for (int i = pit.size<int> () - 1; i >= 0; --i) {
        graph.Erase (pit[i]);
      }
      erased += pit.size<int> ();
      n = graph.Length ();

      ctrl.Msg ("Graph repair: %d nodes in pits the bots could not get out of are erased.", pit.size<int> ());
    }
  }

  // erase fixpoint over forward-bad only, survivors keep their paths
  for (;;) {
    graph.ComputeReachability (forward, backward);

    ystl::Array<int> piece {};
    ystl::Array<int> piece_size {};

    piece.resize (static_cast<size_t> (n));
    ystl::fill (piece, -1);

    for (int x = 0; x < n; ++x) {
      if (!graph.Exists (x) || forward[x] || backward[x] || piece[x] != -1) {
        continue;
      }
      const int id = piece_size.size<int> ();
      int size = 0;

      ystl::Array<int> stack {};
      stack.push (x);
      piece[x] = id;

      // the links both ways inside the cut-off part
      while (!stack.empty ()) {
        const int a = stack.pop ();
        ++size;

        for (const auto &link : graph[a].links) {
          const int b = link.index;

          if (graph.Exists (b) && !forward[b] && !backward[b] && piece[b] == -1) {
            piece[b] = id;
            stack.push (b);
          }
        }

        for (int b = 0; b < n; ++b) {
          if (piece[b] != -1 || !graph.Exists (b) || forward[b] || backward[b]) {
            continue;
          }

          for (const auto &link : graph[b].links) {
            if (link.index == a) {
              piece[b] = id;
              stack.push (b);
              break;
            }
          }
        }
      }
      piece_size.push (size);
    }

    ystl::Array<int> drop {};

    for (int x = 0; x < n; ++x) {
      // day of defeat: the spawn of a team is a pocket the players walk out of and do not come back to, the nodes that lead out of it stay
      if (!graph.Exists (x) || forward[x] || backward[x]) {
        continue;
      }

      if (piece[x] >= 0 && piece_size[piece[x]] >= kKeepPiece) {
        continue;
      }
      drop.push (x);
    }

    if (drop.empty ()) {
      break;
    }

    // walk backwards, so erasing a node does not shift the ones below it
    for (int i = drop.size<int> () - 1; i >= 0; --i) {
      graph.Erase (drop[i]);
    }
    erased += drop.size<int> ();
    n = graph.Length ();
  }
  LogGraphStats ("post-repair");

  if (relinked > 0 || erased > 0) {
    ctrl.Debug ("Graph repair: relinked %d paths, erased %d nodes.", relinked, erased);
  }

  // storage requires a minimum node count, do not even ask below it
  if (graph.Length () < kMaxNodeLinks) {
    return false;
  }

  // structural damage is never saveable, crashes lurk behind it
  const auto m = graph.Length ();

  for (int x = 0; x < m; ++x) {
    if (!graph.Exists (x)) {
      continue;
    }
    const auto &path = graph[x];

    if (path.number != x) {
      return false;
    }

    for (const auto &link : path.links) {
      if (link.index == kInvalidNodeIndex) {
        continue;
      }

      if (link.index == x || !graph.Exists (link.index)) {
        return false;
      }
    }

    if (has_flag (path.flags, NodeFlag::Camp) && path.end.empty ()) {
      return false;
    }

    if (!forward[x] && !backward[x]) {
      return false; // erase fixpoint guarantees none, safety net
    }
  }

  if (pieces_seen > 0) {
    ctrl.Msg ("Graph repair: %d pieces of the graph that the bots could not get into or out of, %d bridges made for them.", pieces_seen, piece_links);
  }

  // backward one-way survivors are playable, planners handle directed graphs
  int one_way = 0;

  for (int x = 0; x < m; ++x) {
    if (graph.Exists (x) && (!backward[x] || !forward[x])) {
      ++one_way;
    }
  }

  if (one_way > 0) {
    ctrl.Msg ("Graph repair: %d one-way nodes kept, bots may not return from them.", one_way);
  }
  return true;
}

bool GraphAnalyze::Repair () {
  // standalone self-repair: run the analyzed-graph passes without a full re-analysis

  if (graph.Length () < 1) {
    ctrl.Msg ("Graph is empty, nothing to repair.");
    return false;
  }

  // silence per-link chatter, summary is logged once below
  struct SilenceGuard {
    SilenceGuard () {
      graph.SetMessageSilence (true);
    }
    ~SilenceGuard () {
      graph.SetMessageSilence (false);
    }
  };
  SilenceGuard silence {};

  const int nodes_before = graph.Length ();

  LogGraphStats ("fix: before");

  // optimizer passes to a fixed point, then the atomic tail of the analyze finish
  ystl::fill (optimized_nodes_, false);
  opt_pass_ = 0;

  while (OptimizeSlice ()) {
  }
  Cleanup ();

  // relink islands and erase leftovers
  RepairConnectivity ();

  // refresh wayzone radius so bots vary their origin again
  for (int i = 0; i < graph.Length (); ++i) {
    if (graph.Exists (i)) {
      graph.CalculatePathRadius (i);
    }
  }

  LogGraphStats ("fix: after");

  // structural sanity: numbering, dangling/self links and forward reachability
  const int nodes_after = graph.Length ();
  bool sane = true;

  for (int i = 0; sane && i < nodes_after; ++i) {
    if (!graph.Exists (i)) {
      continue;
    }
    if (graph[i].number != i) {
      sane = false;
      break;
    }
    for (const auto &link : graph[i].links) {
      if (link.index != kInvalidNodeIndex && (link.index == i || !graph.Exists (link.index))) {
        sane = false;
        break;
      }
    }
  }

  if (sane) {
    ystl::Array<bool> forward {}, backward {};
    graph.ComputeReachability (forward, backward);

    for (int i = 0; sane && i < nodes_after && i < static_cast<int> (forward.size ()); ++i) {
      if (graph.Exists (i) && !forward[i] && !backward[i]) {
        sane = false;
      }
    }
  }

  ctrl.Msg ("Graph repair finished. Nodes: %d -> %d, sanity %s.", nodes_before, nodes_after, sane ? "OK" : "FAILED");
  LogSanityBreakdown ();

  return sane;
}

void GraphAnalyze::DisplayOverlayMessage () const {
  auto listenserver_edict = game.GetLocalEntity ();

  if (game.IsNullEntity (listenserver_edict) || !is_analyzing_) {
    return;
  }
  constexpr ystl::StringRef analyze_hud_messsage = "+-----------------------------------------------------------------+\n"
                                                   "         Map analysis for bots is in progress. Please Wait..       \n"
                                                   "+-----------------------------------------------------------------+\n";

  hudtextparms_t text_params {
    .x = -1.0f,
    .y = -1.0f,
    .effect = 1,
    .r1 = static_cast<uint8_t> (255),
    .g1 = static_cast<uint8_t> (31),
    .b1 = static_cast<uint8_t> (75),
    .a1 = static_cast<uint8_t> (0),
    .r2 = static_cast<uint8_t> (255),
    .g2 = static_cast<uint8_t> (31),
    .b2 = static_cast<uint8_t> (75),
    .a2 = static_cast<uint8_t> (0),
    .fadeinTime = 0.0078125f,
    .fadeoutTime = 0.0078125f,
    .holdTime = 1.0f,
    .fxTime = 0.25f,
    .channel = 1,
  };

  game.SendHudMessage (listenserver_edict, text_params, analyze_hud_messsage);
}

void GraphAnalyze::Flood (const ystl::Vector &pos, const ystl::Vector &next, float range) {
  range *= 0.75f;

  Trace::Result tr {};
  trace.Hull (pos, { next.x, next.y, next.z + 19.0f }, TraceIgnore::Monsters, head_hull, nullptr, &tr);

  // we're can't reach next point
  if (!ystl::fequal (tr.fraction, 1.0f) && !game.IsBreakableEntity (tr.hit)) {
    return;
  }

  // we're have something in around, skip
  if (graph.Exists (graph.GetForAnalyzer (tr.end_pos, range))) {
    return;
  }
  trace.Hull (tr.end_pos, { tr.end_pos.x, tr.end_pos.y, tr.end_pos.z - 999.0f }, TraceIgnore::Monsters, head_hull, nullptr, &tr);

  // ground is away for a break
  if (ystl::fequal (tr.fraction, 1.0f)) {
    return;
  }
  const ystl::Vector next_pos = { tr.end_pos.x, tr.end_pos.y, tr.end_pos.z + 19.0f };

  const int end_index = graph.GetForAnalyzer (next_pos, range);
  const int target_index = graph.GetNearestNoBuckets (next_pos, 250.0f);

  if (graph.Exists (end_index) || !graph.Exists (target_index)) {
    return;
  }
  const auto &target_pos = graph[target_index].origin;

  // re-check there's nothing nearby, and add something we're want
  if (!graph.Exists (graph.GetNearestNoBuckets (next_pos, range))) {
    is_crouch_ = false;
    trace.Line (next_pos, { next_pos.x, next_pos.y, next_pos.z + 36.0f }, TraceIgnore::Monsters, nullptr, &tr);

    if (!ystl::fequal (tr.fraction, 1.0f)) {
      is_crouch_ = true;
    }
    auto test_pos = is_crouch_ ? ystl::Vector { next_pos.x, next_pos.y, next_pos.z - 18.0f } : next_pos;

    if ((graph.IsNodeReacheable (target_pos, test_pos) && graph.IsNodeReacheable (test_pos, target_pos)) ||
        (graph.IsNodeReacheableWithJump (test_pos, target_pos) && graph.IsNodeReacheableWithJump (target_pos, test_pos))) {

      graph.Add (NodeAddFlag::Normal, is_crouch_ ? ystl::Vector { next_pos.x, next_pos.y, next_pos.z - 9.0f } : next_pos);
    }
  }
}

void GraphAnalyze::FloodClimb (int from, const ystl::Vector &next, float range) {
  const ystl::Vector origin = graph[from].origin;
  ystl::Vector end {};

  // only a climb is interesting here, the level ground and the drops are the work of the flood above
  if (!graph.WalkTowards (origin, next, end) || end.z - origin.z < 24.0f) {
    return;
  }
  range *= 0.75f;

  // the end of the walk is the center of the standing hull, the nodes of the flood stand a little higher
  const ystl::Vector next_pos { end.x, end.y, end.z + 1.0f };

  if (graph.Exists (graph.GetForAnalyzer (next_pos, range)) || graph.Exists (graph.GetNearestNoBuckets (next_pos, range))) {
    return;
  }
  graph.Add (NodeAddFlag::Normal, next_pos);

  // the node check turns down the links of a rise, the walk is proven
  LinkNodes (from, graph.GetNearestNoBuckets (next_pos, 8.0f));
}

bool GraphAnalyze::MarkCampsSlice () {
  if (!has_flag (FinishFlags (), AnalyzeFinish::MarkCamps)) {
    return true;
  }
  slice_.start ();
  constexpr float kCornerRange = 240.0f; // wall probe distance
  constexpr float kSightRange = 1024.0f; // sightline probe distance
  constexpr float kMinSight = 450.0f; // shortest acceptable sightline

  constexpr int kRays = 8; // horizontal wall probes
  constexpr float kCampSpacing = 400.0f; // min distance between camp nodes
  constexpr int kMaxCamps = 64; // global cap

  constexpr auto kProtected = NodeFlag::Goal | NodeFlag::Ladder | NodeFlag::Camp | NodeFlag::Button;

  // previously accepted spots carry over via their flags
  ystl::SmallArray<ystl::Vector> accepted {};
  const auto n = graph.Length ();

  for (int i = 0; i < n; ++i) {
    if (graph.Exists (i) && has_flag (graph[i].flags, NodeFlag::Camp)) {
      accepted.push (graph[i].origin);
    }
  }
  Trace::Result tr {};

  for (; camp_cursor_ < n && camps_marked_ < kMaxCamps && SliceLeft (); ++camp_cursor_) {
    const int i = camp_cursor_;

    if (!graph.Exists (i) || !camp_forward_[i] || !camp_backward_[i]) {
      continue;
    }
    auto &path = graph[i];

    if (has_flag (path.flags, kProtected) || HasJumpLink (i)) {
      continue;
    }

    // not in a doorway: a bot that sits there blocks the swing of the door, the door goes back and the others wait at it forever
    bool at_door = false;

    game.SearchEntities (path.origin, 96.0f, [&at_door] (edict_t *ent) {
      if (game.IsDoorEntity (ent)) {
        at_door = true;
        return EntitySearchResult::Break;
      }
      return EntitySearchResult::Continue;
    });

    if (at_door) {
      continue;
    }
    const ystl::Vector eye = path.origin + ystl::Vector { 0.0f, 0.0f, 28.0f };
    bool blocked[kRays] {};

    for (int k = 0; k < kRays; ++k) {
      const ystl::Vector dir = ystl::Vector { 0.0f, static_cast<float> (k) * 45.0f, 0.0f }.forward ();

      trace.Line (eye, eye + dir * kCornerRange, TraceIgnore::Monsters, nullptr, &tr);
      blocked[k] = !ystl::fequal (tr.fraction, 1.0f);
    }

    // longest contiguous open arc, corners only
    int best_start = -1, best_len = 0;

    for (int s = 0; s < kRays; ++s) {
      if (blocked[s]) {
        continue;
      }
      int len = 0;

      while (len < kRays && !blocked[(s + len) % kRays]) {
        ++len;
      }

      if (len > best_len) {
        best_len = len;
        best_start = s;
      }
    }

    if (best_len < 1 || best_len > 6) {
      continue;
    }

    // sightline along the arc middle, closets need not apply
    const float mid_yaw = ystl::wrap_angle ((static_cast<float> (best_start) + static_cast<float> (best_len - 1) * 0.5f) * 45.0f);
    const ystl::Vector mid_dir = ystl::Vector { 0.0f, mid_yaw, 0.0f }.forward ();

    trace.Line (eye, eye + mid_dir * kSightRange, TraceIgnore::Monsters, nullptr, &tr);

    if (tr.fraction * kSightRange < kMinSight) {
      continue;
    }

    // keep spacing between camp nodes
    const bool crowded = ystl::find_if (accepted, [&] (const auto &at) {
      return path.origin.distance_sq (at) < ystl::sqrf (kCampSpacing);
    }) != nullptr;

    if (crowded) {
      continue;
    }

    // facing sweep covers the open arc edges
    const float yaw_a = ystl::wrap_angle ((static_cast<float> (best_start) - 0.5f) * 45.0f);
    const float yaw_b = ystl::wrap_angle ((static_cast<float> (best_start + best_len - 1) + 0.5f) * 45.0f);

    path.flags |= NodeFlag::Crossing;
    path.flags |= NodeFlag::Camp;

    path.start = ystl::Vector { 0.0f, yaw_a, 0.0f };
    path.end = ystl::Vector { 0.0f, yaw_b, 0.0f };
    path.radius = 0.0f;

    accepted.push (path.origin);
    ++camps_marked_;
  }
  const bool done = camp_cursor_ >= n || camps_marked_ >= kMaxCamps;

  if (done && camps_marked_ > 0) {
    ctrl.Msg ("Marked %d corner camp spots.", camps_marked_);
  }
  return done;
}

} // namespace bot
