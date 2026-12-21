-- levels_to_c.lua: print src/game/level_data.c, the C tables for the levels
-- in levels/*.lua, by loading each level file and walking the `level` table
-- it defines. Run from the repo root (the image ships lua):
--   lua tasks/adhoc/replace-nebu-and-lua-with-c/levels_to_c.lua \
--     [LEVELS_DIR] > src/game/level_data.c
-- Each number is written as the shortest decimal that gives the same float
-- the Lua reader produced ((float) of the Lua double), so the tables load
-- the same values the scripts did.

local names = { "ring", "square", "tri" }
local levels_dir = arg[1] or "levels"

local function float_literal(x)
  if x == math.floor(x) and math.abs(x) < 1e7 then
    return string.format("%d.0f", math.floor(x))
  end
  for precision = 1, 9 do
    local text = string.format("%." .. precision .. "g", x)
    if string.pack("f", tonumber(text)) == string.pack("f", x) then
      if not text:find("[.e]") then
        text = text .. ".0"
      end
      return text .. "f"
    end
  end
  error("no float literal for " .. x)
end

local direction_names = {
  [-1] = "LEVEL_DIRECTION_RANDOM",
  [0] = "LEVEL_DIRECTION_DOWN",
  [1] = "LEVEL_DIRECTION_RIGHT",
  [2] = "LEVEL_DIRECTION_UP",
  [3] = "LEVEL_DIRECTION_LEFT",
}

local out = {}
local function emit(line)
  out[#out + 1] = line
end

local function emit_mesh(prefix, mesh)
  emit(string.format("static const level_vertex %s_vertices[] = {", prefix))
  for _, v in ipairs(mesh.vertices) do
    local normal = v.normal or { x = 0, y = 0, z = 0 }
    local uv = v.uv or { u = 0, v = 0 }
    emit(string.format("    {{%s, %s, %s}, {%s, %s, %s}, {%s, %s}},",
      float_literal(v.pos.x), float_literal(v.pos.y), float_literal(v.pos.z),
      float_literal(normal.x), float_literal(normal.y), float_literal(normal.z),
      float_literal(uv.u), float_literal(uv.v)))
  end
  emit("};")
  emit(string.format("static const int %s_triangles[][3] = {", prefix))
  for _, t in ipairs(mesh.indices) do
    emit(string.format("    {%d, %d, %d},", t[1], t[2], t[3]))
  end
  emit("};")
  emit("")
end

local function mesh_initializer(prefix, mesh)
  local d = mesh.shading.textures.diffuse
  return string.format(
    "{%d, %d, {\"%s\", %d, %d, %d, %d}, LEVEL_COUNT_OF(%s_vertices), %s_vertices, LEVEL_COUNT_OF(%s_triangles), %s_triangles}",
    mesh.vertexformat, mesh.shading.lit, d.file, d.min_filter, d.mag_filter,
    d.wrap_s, d.wrap_t, prefix, prefix, prefix, prefix)
end

emit("/* The levels, as C tables: the arena outline the cycles collide with,")
emit("   the spawn points, and the floor and wall meshes. Coordinates are in")
emit("   [0, 1] and are scaled to the arena size (settings grid_size) when the")
emit("   level is scalable. The menu offers them in this order. */")
emit("#include \"game/level_data.h\"")
emit("")
emit("#include <string.h>")
emit("")
emit("#define LEVEL_COUNT_OF(array) ((int)(sizeof(array) / sizeof((array)[0])))")
emit("")

for _, name in ipairs(names) do
  level = nil
  dofile(levels_dir .. "/" .. name .. ".lua")
  emit(string.format("/* %s */", name))
  emit(string.format("static const level_segment %s_boundaries[] = {", name))
  for _, s in ipairs(level.boundary) do
    emit(string.format("    {{%s, %s}, {%s, %s}},",
      float_literal(s[1].x), float_literal(s[1].y),
      float_literal(s[2].x), float_literal(s[2].y)))
  end
  emit("};")
  emit(string.format("static const level_spawn %s_spawn[] = {", name))
  for _, p in ipairs(level.spawn) do
    emit(string.format("    {%s, %s, %s},", float_literal(p.x), float_literal(p.y),
      direction_names[p.dir]))
  end
  emit("};")
  emit_mesh(name .. "_floor", level.geometry.floor)
  emit_mesh(name .. "_arena", level.geometry.arena)
end

emit("const level_data gLevels[] = {")
for _, name in ipairs(names) do
  dofile(levels_dir .. "/" .. name .. ".lua")
  emit(string.format("    {\"%s\", %d, LEVEL_COUNT_OF(%s_boundaries), %s_boundaries,",
    name, level.scalable, name, name))
  emit(string.format("     LEVEL_COUNT_OF(%s_spawn), %s_spawn,", name, name))
  emit(string.format("     %s,", mesh_initializer(name .. "_floor", level.geometry.floor)))
  emit(string.format("     %s},", mesh_initializer(name .. "_arena", level.geometry.arena)))
end
emit("};")
emit("")
emit("const int gLevelCount = LEVEL_COUNT_OF(gLevels);")
emit("")
emit("const level_data* level_Find(const char* name) {")
emit("  for (int i = 0; i < gLevelCount; i++) {")
emit("    if (strcmp(gLevels[i].name, name) == 0) return &gLevels[i];")
emit("  }")
emit("  return nullptr;")
emit("}")

print(table.concat(out, "\n"))
