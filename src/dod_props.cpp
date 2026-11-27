//
// YaPB, started from PODBot by Count Floyd
// Maintained by YaPB Team <yapb@jeefo.net>
//
// SPDX-License-Identifier: Unlicense
//

#include <yapb.h>

namespace bot {

namespace {

// the client props of the map: an env_model with no targetname is removed by the server at its spawn (CEnvModel::Spawn) and drawn by the
// client only, so the traces of the server go through it while a player does not see through it; the dense ones of them stop the sight
// of the bots too (a bot saw and shot a player hidden behind a bush or a barrel)
struct Prop {
  ystl::Vector origin {};
  float cs {}; // the yaw of the model, the box is in its own axes
  float sn {};
  ystl::Vector mins {};
  ystl::Vector maxs {};
};

struct PropModel {
  ystl::String name {};
  bool dense {};
  ystl::Vector mins {};
  ystl::Vector maxs {};
};

ystl::Array<Prop> g_props {};
ystl::Array<PropModel> g_prop_models {};

// the models that hide what is behind them, with the part of the box (seen from above) the model fills: the round bushes and the
// heaps less than the barrels and the tanks; the trees, the wires, the lamps, the grass, the posts, the hedgehogs, the guns, the planes
// and the hills are seen through or have a box much bigger than the model
struct DenseModel {
  const char *name;
  float fill;
};

constexpr DenseModel kDense[] = {
  { "arc_bush", 0.7f }, { "k_bush1", 0.7f }, { "bush_shrubv01", 0.7f }, { "hay", 0.85f }, { "by_rubble_set", 0.75f }, { "sandbags", 1.0f },
  { "wood_barrel1", 0.9f }, { "by_barrel_brown", 0.9f }, { "barrelcrash", 0.9f }, { "tnt_crate", 1.0f }, { "fd_boxes", 0.9f },
  { "furniture", 0.95f }, { "furniture_group-hotel01", 0.85f }, { "bookcase_green", 0.95f }, { "filecabinet", 0.95f }, { "shelves_wood", 0.95f },
  { "grandfather_clock1", 0.95f }, { "generator", 0.9f }, { "door1", 1.0f }, { "well", 0.85f }, { "merd_chim", 0.9f },
  { "sherman", 0.9f }, { "tiger", 0.9f }, { "kingtiger", 0.9f }, { "panzer", 0.9f }, { "snow_panzer", 0.9f }, { "cromwell", 0.9f }, { "jagd", 0.9f },
  { "jeep", 0.85f }, { "dod_jagd_car", 0.9f }, { "car021", 0.9f }, { "truck", 0.9f }, { "fueltruck", 0.9f }, { "fuel_dump", 0.9f },
  { "jed_kubelwagen_camo", 0.85f }, { "jed_kubelwagen_damaged", 0.85f }, { "hk_neucar_shot", 0.85f }, { "by_boat_metal", 0.9f },
  { "cow", 0.8f }, { "horse_statue", 0.8f }, { "dod_jagd_statue", 0.8f }, { "by_statue_snow", 0.8f }, { "dod_jagd_tub", 0.9f },
};

float DenseFill (const char *model) {
  // the name of the file without the folder and the extension, the case does not matter (k_bush1 and K_bush1)
  const char *base = strrchr (model, '/');
  base = base ? base + 1 : model;

  char name[64] {};
  size_t length = 0;

  while (base[length] && base[length] != '.' && length + 1 < sizeof (name)) {
    name[length] = static_cast<char> (tolower (static_cast<unsigned char> (base[length])));
    ++length;
  }

  for (const auto &dense : kDense) {
    if (strcmp (dense.name, name) == 0) {
      return dense.fill;
    }
  }
  return 0.0f;
}

const PropModel &FindModel (const ystl::String &name) {
  for (const auto &model : g_prop_models) {
    if (model.name == name) {
      return model;
    }
  }
  PropModel model {};
  model.name = name;

  const float fill = DenseFill (name.chars ());

  // the box of the first sequence of the studio model (the box of the header is empty in the models of the maps)
  if (fill > 0.0f) {
    int length = 0;
    auto *data = static_cast<uint8_t *> (engfuncs.pfnLoadFileForMe (const_cast<char *> (name.chars ()), &length));

    if (data) {
      int count = 0;
      int index = 0;

      if (length >= 172 && memcmp (data, "IDST", 4) == 0) {
        memcpy (&count, data + 164, sizeof (count));
        memcpy (&index, data + 168, sizeof (index));
      }

      if (count > 0 && index > 0 && index + 120 <= length) {
        float box[6] {};
        memcpy (box, data + index + 96, sizeof (box));

        const float cx = (box[0] + box[3]) * 0.5f;
        const float cy = (box[1] + box[4]) * 0.5f;
        const float hx = (box[3] - box[0]) * 0.5f * fill;
        const float hy = (box[4] - box[1]) * 0.5f * fill;

        // a model smaller than the eyes of a crouching player hides nothing worth it
        if (box[5] - box[2] >= 24.0f && hx >= 8.0f && hy >= 8.0f) {
          model.dense = true;
          model.mins = { cx - hx, cy - hy, box[2] };
          model.maxs = { cx + hx, cy + hy, box[5] };
        }
      }
      engfuncs.pfnFreeFile (data);
    }
  }
  g_prop_models.push (model);

  return g_prop_models.last ();
}

const char *SkipSpace (const char *p, const char *end) {
  while (p < end && *p != '"' && *p != '{' && *p != '}') {
    ++p;
  }
  return p;
}

// the next quoted string of the text of the entities, nullptr at the end
const char *ReadQuoted (const char *p, const char *end, ystl::String &out) {
  if (p >= end || *p != '"') {
    return nullptr;
  }
  const char *start = ++p;

  while (p < end && *p != '"') {
    ++p;
  }
  out.assign (start, static_cast<size_t> (p - start));

  return p < end ? p + 1 : nullptr;
}

} // namespace

void dod::LoadProps () {
  ClearProps ();

  int length = 0;
  auto *data = static_cast<uint8_t *> (engfuncs.pfnLoadFileForMe (const_cast<char *> (ystl::strings.format ("maps/%s.bsp", game.GetMapName ())), &length));

  if (!data) {
    return;
  }
  int version = 0;
  int offset = 0;
  int size = 0;

  if (length >= 12) {
    memcpy (&version, data, sizeof (version));
    memcpy (&offset, data + 4, sizeof (offset));
    memcpy (&size, data + 8, sizeof (size));
  }

  // the entities of the map, the lump 0 of the bsp: { "key" "value" ... }
  if (version == 30 && offset > 0 && size > 0 && offset + size <= length) {
    const char *p = reinterpret_cast<const char *> (data + offset);
    const char *end = p + size;

    ystl::String key {};
    ystl::String value {};

    while (p && p < end) {
      p = SkipSpace (p, end);

      if (p >= end || *p != '{') {
        if (p < end) {
          ++p;
        }
        continue;
      }
      ++p;

      bool env_model = false;
      bool named = false;
      ystl::String model {};
      ystl::Vector origin {};
      float yaw = 0.0f;

      while (p && p < end) {
        p = SkipSpace (p, end);

        if (p >= end || *p == '}' || *p == '{') {
          break;
        }
        p = ReadQuoted (p, end, key);

        if (p) {
          p = SkipSpace (p, end);
          p = ReadQuoted (p, end, value);
        }

        if (!p) {
          break;
        }

        if (key == "classname") {
          env_model = value == "env_model";
        }
        else if (key == "targetname") {
          named = !value.empty ();
        }
        else if (key == "model") {
          model = value;
        }
        else if (key == "origin") {
          sscanf (value.chars (), "%f %f %f", &origin.x, &origin.y, &origin.z);
        }
        else if (key == "angles") {
          float pitch = 0.0f, roll = 0.0f;
          sscanf (value.chars (), "%f %f %f", &pitch, &yaw, &roll);
        }
      }

      if (p && p < end && *p == '}') {
        ++p;
      }

      if (!env_model || named || model.empty ()) {
        continue;
      }
      const auto &found = FindModel (model);

      if (!found.dense) {
        continue;
      }
      AddProp (origin, yaw, found.mins, found.maxs);
    }
  }
  engfuncs.pfnFreeFile (data);
}

void dod::AddProp (const ystl::Vector &origin, float yaw, const ystl::Vector &mins, const ystl::Vector &maxs) {
  Prop prop {};
  prop.origin = origin;
  prop.cs = ystl::cosf (ystl::deg2rad (yaw));
  prop.sn = ystl::sinf (ystl::deg2rad (yaw));
  prop.mins = mins;
  prop.maxs = maxs;

  g_props.push (prop);
}

void dod::ClearProps () {
  g_props.clear ();
  g_prop_models.clear ();
}

int dod::PropCount () {
  return g_props.size<int> ();
}

bool dod::PropBlocks (const ystl::Vector &from, const ystl::Vector &to) {
  // the segment in the axes of each prop against its box (the slabs); a prop the eyes or the target are in (the nest of the sandbags,
  // the box of which takes the inside of the ring too) does not count
  for (const auto &prop : g_props) {
    auto local = [&] (const ystl::Vector &point) {
      const ystl::Vector d = point - prop.origin;
      return ystl::Vector { d.x * prop.cs + d.y * prop.sn, -d.x * prop.sn + d.y * prop.cs, d.z };
    };
    const auto a = local (from);
    const auto b = local (to);

    auto inside = [&] (const ystl::Vector &p) {
      return p.x > prop.mins.x - 8.0f && p.x < prop.maxs.x + 8.0f && p.y > prop.mins.y - 8.0f && p.y < prop.maxs.y + 8.0f && p.z > prop.mins.z - 8.0f &&
        p.z < prop.maxs.z + 8.0f;
    };

    if (inside (a) || inside (b)) {
      continue;
    }
    float enter = 0.0f;
    float leave = 1.0f;
    bool misses = false;

    for (int axis = 0; axis < 3 && !misses; ++axis) {
      const float start = a[axis];
      const float delta = b[axis] - start;

      if (ystl::abs (delta) < 1e-4f) {
        misses = start < prop.mins[axis] || start > prop.maxs[axis];
        continue;
      }
      float t0 = (prop.mins[axis] - start) / delta;
      float t1 = (prop.maxs[axis] - start) / delta;

      if (t0 > t1) {
        ystl::swap (t0, t1);
      }
      enter = ystl::max (enter, t0);
      leave = ystl::min (leave, t1);

      misses = enter > leave;
    }

    if (!misses) {
      return true;
    }
  }
  return false;
}

} // namespace bot
