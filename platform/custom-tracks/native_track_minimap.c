#include <platform/custom-tracks/native_track_minimap.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_validate.h>
#include <platform/native_bytes.h>
#include <SDL3/SDL.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* After the system headers: it redirects some of their functions. */
#include <common.h>

enum
{
	/* Drivable ground, unless it kills, triggers or is not solid. */
	TRACK_MINIMAP_NOT_ROAD = QUADBLOCK_FLAG_KILL_PLANE | QUADBLOCK_FLAG_TRIGGER | QUADBLOCK_FLAG_NO_COLLISION_RESPONSE,
	TRACK_MINIMAP_NO_LINK = 0xff,

	TRACK_MINIMAP_MAX_QUADS = 0x10000,
	TRACK_MINIMAP_MAX_NODES = 256,
	TRACK_MINIMAP_CORNERS = 4,
	/* The widest and the tallest retail race maps. */
	TRACK_MINIMAP_BOX_WIDTH = 95,
	TRACK_MINIMAP_BOX_HEIGHT = 94,
	TRACK_MINIMAP_MARGIN = 2,
	TRACK_MINIMAP_SAMPLES = 4,
	/* How far from the route a surface piece may be and still belong to it. */
	TRACK_MINIMAP_ROUTE_REACH = 600,
	TRACK_MINIMAP_WHITE = 0x7fff,
	TRACK_MINIMAP_FILE_VERSION = 1,
	TRACK_MINIMAP_PATH_BYTES = 1024,
};

/* A screen pixel of the race HUD is narrower than it is tall. */
#define TRACK_MINIMAP_PIXEL_ASPECT 1.6f
#define TRACK_MINIMAP_ROUTE_WIDTH 3.0f
#define TRACK_MINIMAP_BRIDGE_WIDTH 1.5f

static const char s_trackMinimapMagic[4] = {'C', 'T', 'R', 'M'};

struct TrackMinimapPoint
{
	float x, y;
};

struct TrackMinimapQuad
{
	struct TrackMinimapPoint corners[TRACK_MINIMAP_CORNERS];
	bool kept;
};

struct TrackMinimapLine
{
	struct TrackMinimapPoint a, b;
};

struct TrackMinimapGeometry
{
	struct TrackMinimapQuad *quads;
	int quadCount;
	struct TrackMinimapLine route[TRACK_MINIMAP_MAX_NODES * 3];
	int routeCount;
};

static struct TrackMinimapPoint TrackMinimap_Ground(SVec3 position)
{
	return (struct TrackMinimapPoint){position.x, position.z};
}

/* LEV structures are copied out: their pointers are offsets into the payload. */
static bool TrackMinimap_ReadRoute(struct TrackMinimapGeometry *geometry, const unsigned char *base, size_t size)
{
	uint32_t count = NativeBytes_ReadLE32(base + offsetof(struct Level, cnt_restart_points));
	uint32_t nodes = NativeBytes_ReadLE32(base + offsetof(struct Level, ptr_restart_points));
	if (count == 0 || count > TRACK_MINIMAP_MAX_NODES || !NativeTrackValidate_Range(size, nodes, count, sizeof(struct CheckpointNode)))
	{
		return false;
	}
	for (uint32_t i = 0; i < count; i++)
	{
		struct CheckpointNode node, other;
		memcpy(&node, base + nodes + i * sizeof(node), sizeof(node));
		/* The backward link repeats a forward one. */
		const u8 links[] = {node.nextIndex_forward, node.nextIndex_left, node.nextIndex_right};
		for (size_t link = 0; link < sizeof(links) / sizeof(links[0]); link++)
		{
			if (links[link] != TRACK_MINIMAP_NO_LINK && links[link] < count)
			{
				memcpy(&other, base + nodes + links[link] * sizeof(other), sizeof(other));
				geometry->route[geometry->routeCount++] =
				    (struct TrackMinimapLine){TrackMinimap_Ground(node.pos), TrackMinimap_Ground(other.pos)};
			}
		}
	}
	return geometry->routeCount != 0;
}

static bool TrackMinimap_ReadSurfaces(struct TrackMinimapGeometry *geometry, const unsigned char *base, size_t size,
                                      NativeTrackMinimapSlowTerrain isSlow)
{
	uint32_t meshAt = NativeBytes_ReadLE32(base + offsetof(struct Level, ptr_mesh_info));
	struct mesh_info mesh;
	if (!NativeTrackValidate_Range(size, meshAt, 1, sizeof(mesh)))
	{
		return false;
	}
	memcpy(&mesh, base + meshAt, sizeof(mesh));
	uint32_t quadCount = (uint32_t)mesh.numQuadBlock, vertexCount = (uint32_t)mesh.numVertex;
	size_t quads = (uintptr_t)mesh.ptrQuadBlockArray, vertices = (uintptr_t)mesh.ptrVertexArray;
	if (quadCount > TRACK_MINIMAP_MAX_QUADS || !NativeTrackValidate_Range(size, quads, quadCount, sizeof(struct QuadBlock)) ||
	    !NativeTrackValidate_Range(size, vertices, vertexCount, sizeof(struct LevVertex)))
	{
		return false;
	}
	geometry->quads = calloc(quadCount + 1, sizeof(*geometry->quads));
	if (geometry->quads == NULL)
	{
		return false;
	}
	/* Corner indices in outline order. */
	static const int corners[TRACK_MINIMAP_CORNERS] = {0, 1, 3, 2};
	for (uint32_t i = 0; i < quadCount; i++)
	{
		struct QuadBlock quad;
		memcpy(&quad, base + quads + i * sizeof(quad), sizeof(quad));
		if ((quad.quadFlags & QUADBLOCK_FLAG_GROUND) == 0 || (quad.quadFlags & TRACK_MINIMAP_NOT_ROAD) != 0 || isSlow(quad.terrain_type))
		{
			continue;
		}
		struct TrackMinimapQuad *out = &geometry->quads[geometry->quadCount];
		bool valid = true;
		for (int corner = 0; corner < TRACK_MINIMAP_CORNERS; corner++)
		{
			unsigned int index = quad.index[corners[corner]];
			if (index >= vertexCount)
			{
				valid = false;
				break;
			}
			struct LevVertex vertex;
			memcpy(&vertex, base + vertices + index * sizeof(vertex), sizeof(vertex));
			out->corners[corner] = TrackMinimap_Ground(vertex.pos);
		}
		geometry->quadCount += valid;
	}
	return true;
}

static float TrackMinimap_SegmentDistance(struct TrackMinimapPoint p, const struct TrackMinimapLine *line)
{
	float dx = line->b.x - line->a.x, dy = line->b.y - line->a.y;
	float length = dx * dx + dy * dy;
	float t = length > 0 ? ((p.x - line->a.x) * dx + (p.y - line->a.y) * dy) / length : 0;
	t = t < 0 ? 0 : t > 1 ? 1 : t;
	float x = p.x - line->a.x - t * dx, y = p.y - line->a.y - t * dy;
	return sqrtf(x * x + y * y);
}

static bool TrackMinimap_NearRoute(const struct TrackMinimapGeometry *geometry, const struct TrackMinimapQuad *quad)
{
	struct TrackMinimapPoint centre = {0, 0};
	for (int i = 0; i < TRACK_MINIMAP_CORNERS; i++)
	{
		centre.x += quad->corners[i].x / TRACK_MINIMAP_CORNERS;
		centre.y += quad->corners[i].y / TRACK_MINIMAP_CORNERS;
	}
	for (int i = 0; i < geometry->routeCount; i++)
	{
		if (TrackMinimap_SegmentDistance(centre, &geometry->route[i]) < TRACK_MINIMAP_ROUTE_REACH)
		{
			return true;
		}
	}
	return false;
}

static int TrackMinimap_Root(int *parents, int i)
{
	while (parents[i] != i)
	{
		parents[i] = parents[parents[i]];
		i = parents[i];
	}
	return i;
}

struct TrackMinimapShared
{
	struct TrackMinimapPoint point;
	/* The quad that first used this point, plus one. */
	int owner;
};

static int TrackMinimap_SharedOwner(struct TrackMinimapShared *table, size_t slots, struct TrackMinimapPoint point, int quad)
{
	uint32_t hash = (uint32_t)(int)point.x * 73856093u ^ (uint32_t)(int)point.y * 19349663u;
	for (size_t slot = hash & (slots - 1);; slot = (slot + 1) & (slots - 1))
	{
		if (table[slot].owner == 0)
		{
			table[slot] = (struct TrackMinimapShared){point, quad + 1};
			return quad;
		}
		if (table[slot].point.x == point.x && table[slot].point.y == point.y)
		{
			return table[slot].owner - 1;
		}
	}
}

/* Keeps the connected pieces of surface that the route runs over, which keeps
   branches and drops drivable scenery. */
static bool TrackMinimap_KeepRoutePieces(struct TrackMinimapGeometry *geometry)
{
	size_t slots = 16;
	while (slots < (size_t)geometry->quadCount * TRACK_MINIMAP_CORNERS * 2)
	{
		slots *= 2;
	}
	struct TrackMinimapShared *shared = calloc(slots, sizeof(*shared));
	int *parents = malloc(((size_t)geometry->quadCount + 1) * sizeof(*parents));
	bool *routed = calloc((size_t)geometry->quadCount + 1, sizeof(*routed));
	bool ok = shared != NULL && parents != NULL && routed != NULL;
	for (int i = 0; ok && i < geometry->quadCount; i++)
	{
		parents[i] = i;
		for (int corner = 0; corner < TRACK_MINIMAP_CORNERS; corner++)
		{
			int owner = TrackMinimap_SharedOwner(shared, slots, geometry->quads[i].corners[corner], i);
			parents[TrackMinimap_Root(parents, i)] = TrackMinimap_Root(parents, owner);
		}
	}
	for (int i = 0; ok && i < geometry->quadCount; i++)
	{
		if (TrackMinimap_NearRoute(geometry, &geometry->quads[i]))
		{
			routed[TrackMinimap_Root(parents, i)] = true;
		}
	}
	for (int i = 0; ok && i < geometry->quadCount; i++)
	{
		geometry->quads[i].kept = routed[TrackMinimap_Root(parents, i)];
	}
	free(shared);
	free(parents);
	free(routed);
	return ok;
}

/* The same quarter turns as UI_Map_GetIconPos, towards screen right and down. */
static struct TrackMinimapPoint TrackMinimap_Rotate(struct TrackMinimapPoint p, int mode)
{
	switch (mode)
	{
	case UI_MAP_MODE_90_DEGREES:
		return (struct TrackMinimapPoint){-p.y, p.x};
	case UI_MAP_MODE_180_DEGREES:
		return (struct TrackMinimapPoint){-p.x, -p.y};
	case UI_MAP_MODE_270_DEGREES:
		return (struct TrackMinimapPoint){p.y, -p.x};
	default:
		return p;
	}
}

struct TrackMinimapBounds
{
	struct TrackMinimapPoint min, max;
};

static void TrackMinimap_Include(struct TrackMinimapBounds *bounds, struct TrackMinimapPoint p)
{
	bounds->min.x = fminf(bounds->min.x, p.x);
	bounds->min.y = fminf(bounds->min.y, p.y);
	bounds->max.x = fmaxf(bounds->max.x, p.x);
	bounds->max.y = fmaxf(bounds->max.y, p.y);
}

static struct TrackMinimapBounds TrackMinimap_Bounds(const struct TrackMinimapGeometry *geometry, bool surfaces)
{
	struct TrackMinimapBounds bounds = {{INFINITY, INFINITY}, {-INFINITY, -INFINITY}};
	for (int i = 0; i < geometry->routeCount; i++)
	{
		TrackMinimap_Include(&bounds, geometry->route[i].a);
		TrackMinimap_Include(&bounds, geometry->route[i].b);
	}
	for (int i = 0; surfaces && i < geometry->quadCount; i++)
	{
		for (int corner = 0; geometry->quads[i].kept && corner < TRACK_MINIMAP_CORNERS; corner++)
		{
			TrackMinimap_Include(&bounds, geometry->quads[i].corners[corner]);
		}
	}
	return bounds;
}

/* World to image pixels. */
struct TrackMinimapProjection
{
	int mode;
	float scale;
	struct TrackMinimapPoint origin;
};

static struct TrackMinimapPoint TrackMinimap_Project(const struct TrackMinimapProjection *projection, struct TrackMinimapPoint p)
{
	p = TrackMinimap_Rotate(p, projection->mode);
	return (struct TrackMinimapPoint){(p.x - projection->origin.x) * projection->scale * TRACK_MINIMAP_PIXEL_ASPECT,
	                                  (p.y - projection->origin.y) * projection->scale};
}

/* Picks the quarter turn that fills the box best, and sizes the image. */
static bool TrackMinimap_Fit(struct TrackMinimapBounds world, struct NativeTrackMinimap *map, struct TrackMinimapProjection *projection)
{
	const float roomX = TRACK_MINIMAP_BOX_WIDTH - 2 * TRACK_MINIMAP_MARGIN;
	const float roomY = TRACK_MINIMAP_BOX_HEIGHT - 2 * TRACK_MINIMAP_MARGIN;
	struct TrackMinimapPoint size = {0, 0};
	projection->scale = 0;
	for (int mode = 0; mode < UI_MAP_MODES; mode++)
	{
		struct TrackMinimapBounds turned = {{INFINITY, INFINITY}, {-INFINITY, -INFINITY}};
		TrackMinimap_Include(&turned, TrackMinimap_Rotate(world.min, mode));
		TrackMinimap_Include(&turned, TrackMinimap_Rotate(world.max, mode));
		float width = turned.max.x - turned.min.x, height = turned.max.y - turned.min.y;
		if (width <= 0 || height <= 0)
		{
			return false;
		}
		float scale = fminf(roomX / (width * TRACK_MINIMAP_PIXEL_ASPECT), roomY / height);
		/* Opposite turns fit alike; the margin keeps the first of them. */
		if (scale > projection->scale * 1.001f)
		{
			*projection = (struct TrackMinimapProjection){mode, scale, turned.min};
			size = (struct TrackMinimapPoint){width, height};
		}
	}
	map->map.width = (int)ceilf(size.x * projection->scale * TRACK_MINIMAP_PIXEL_ASPECT) + 2 * TRACK_MINIMAP_MARGIN;
	map->map.height = (int)ceilf(size.y * projection->scale) + 2 * TRACK_MINIMAP_MARGIN;
	map->map.width = map->map.width > TRACK_MINIMAP_BOX_WIDTH ? TRACK_MINIMAP_BOX_WIDTH : map->map.width;
	/* The HUD draws the map as two halves of equal height. */
	map->map.height += map->map.height & 1;
	map->map.height = map->map.height > TRACK_MINIMAP_BOX_HEIGHT ? TRACK_MINIMAP_BOX_HEIGHT : map->map.height;
	map->map.topHeight = map->map.height / 2;
	map->mode = projection->mode;
	projection->origin.x -= TRACK_MINIMAP_MARGIN / (projection->scale * TRACK_MINIMAP_PIXEL_ASPECT);
	projection->origin.y -= TRACK_MINIMAP_MARGIN / projection->scale;
	return true;
}

static short TrackMinimap_Short(float value)
{
	return (short)lrintf(value < INT16_MIN ? INT16_MIN : value > INT16_MAX ? INT16_MAX : value);
}

/* Records the world rectangle under the image, undoing the rotation. */
static void TrackMinimap_SetWorld(struct NativeTrackMinimap *map, const struct TrackMinimapProjection *projection)
{
	struct TrackMinimapPoint corner = projection->origin;
	struct TrackMinimapPoint opposite = {corner.x + map->map.width / (projection->scale * TRACK_MINIMAP_PIXEL_ASPECT),
	                                     corner.y + map->map.height / projection->scale};
	int inverse = (UI_MAP_MODES - projection->mode) % UI_MAP_MODES;
	struct TrackMinimapBounds world = {{INFINITY, INFINITY}, {-INFINITY, -INFINITY}};
	TrackMinimap_Include(&world, TrackMinimap_Rotate(corner, inverse));
	TrackMinimap_Include(&world, TrackMinimap_Rotate(opposite, inverse));
	map->worldStartX = TrackMinimap_Short(world.min.x);
	map->worldStartY = TrackMinimap_Short(world.min.y);
	map->worldEndX = TrackMinimap_Short(world.max.x);
	map->worldEndY = TrackMinimap_Short(world.max.y);
}

/* Even-odd test, so either winding works. */
static bool TrackMinimap_Inside(const struct TrackMinimapPoint corners[TRACK_MINIMAP_CORNERS], struct TrackMinimapPoint p)
{
	bool inside = false;
	for (int i = 0, last = TRACK_MINIMAP_CORNERS - 1; i < TRACK_MINIMAP_CORNERS; last = i++)
	{
		struct TrackMinimapPoint a = corners[i], b = corners[last];
		if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y))
		{
			inside = !inside;
		}
	}
	return inside;
}

enum
{
	TRACK_MINIMAP_MASK_WIDTH = TRACK_MINIMAP_BOX_WIDTH * TRACK_MINIMAP_SAMPLES,
	TRACK_MINIMAP_MASK_HEIGHT = TRACK_MINIMAP_BOX_HEIGHT * TRACK_MINIMAP_SAMPLES,
};

/* Marks the samples of a bounding box that belong to a quad or a thick line. */
static void TrackMinimap_Mark(unsigned char *mask, struct TrackMinimapBounds box, const struct TrackMinimapPoint *quad,
                              const struct TrackMinimapLine *line, float radius)
{
	int left = (int)floorf((box.min.x - radius) * TRACK_MINIMAP_SAMPLES), top = (int)floorf((box.min.y - radius) * TRACK_MINIMAP_SAMPLES);
	int right = (int)ceilf((box.max.x + radius) * TRACK_MINIMAP_SAMPLES), bottom = (int)ceilf((box.max.y + radius) * TRACK_MINIMAP_SAMPLES);
	left = left < 0 ? 0 : left;
	top = top < 0 ? 0 : top;
	right = right > TRACK_MINIMAP_MASK_WIDTH ? TRACK_MINIMAP_MASK_WIDTH : right;
	bottom = bottom > TRACK_MINIMAP_MASK_HEIGHT ? TRACK_MINIMAP_MASK_HEIGHT : bottom;
	for (int y = top; y < bottom; y++)
	{
		for (int x = left; x < right; x++)
		{
			struct TrackMinimapPoint p = {(x + 0.5f) / TRACK_MINIMAP_SAMPLES, (y + 0.5f) / TRACK_MINIMAP_SAMPLES};
			if (quad != NULL ? TrackMinimap_Inside(quad, p) : TrackMinimap_SegmentDistance(p, line) <= radius)
			{
				mask[y * TRACK_MINIMAP_MASK_WIDTH + x] = 1;
			}
		}
	}
}

/* A pixel is lit when at least half of its samples are. */
static void TrackMinimap_Resolve(const unsigned char *mask, struct NativeTrackMap *map)
{
	for (int y = 0; y < map->height; y++)
	{
		for (int x = 0; x < map->width; x++)
		{
			int lit = 0;
			for (int sample = 0; sample < TRACK_MINIMAP_SAMPLES * TRACK_MINIMAP_SAMPLES; sample++)
			{
				lit += mask[(y * TRACK_MINIMAP_SAMPLES + sample / TRACK_MINIMAP_SAMPLES) * TRACK_MINIMAP_MASK_WIDTH +
				            x * TRACK_MINIMAP_SAMPLES + sample % TRACK_MINIMAP_SAMPLES];
			}
			map->pixels[y * NATIVE_TRACK_MAP_TEXTURE_SIZE + x] =
			    lit * 2 >= TRACK_MINIMAP_SAMPLES * TRACK_MINIMAP_SAMPLES ? TRACK_MINIMAP_WHITE : 0;
		}
	}
}

static bool TrackMinimap_Draw(const struct TrackMinimapGeometry *geometry, enum NativeTrackMinimapStyle style,
                              struct NativeTrackMinimap *map)
{
	bool surfaces = style == NATIVE_TRACK_MINIMAP_DETAILED;
	struct TrackMinimapProjection projection = {0};
	memset(map, 0, sizeof(*map));
	if (!TrackMinimap_Fit(TrackMinimap_Bounds(geometry, surfaces), map, &projection))
	{
		return false;
	}
	unsigned char *mask = calloc(TRACK_MINIMAP_MASK_WIDTH, TRACK_MINIMAP_MASK_HEIGHT);
	if (mask == NULL)
	{
		return false;
	}
	for (int i = 0; surfaces && i < geometry->quadCount; i++)
	{
		if (!geometry->quads[i].kept)
		{
			continue;
		}
		struct TrackMinimapPoint corners[TRACK_MINIMAP_CORNERS];
		struct TrackMinimapBounds box = {{INFINITY, INFINITY}, {-INFINITY, -INFINITY}};
		for (int corner = 0; corner < TRACK_MINIMAP_CORNERS; corner++)
		{
			corners[corner] = TrackMinimap_Project(&projection, geometry->quads[i].corners[corner]);
			TrackMinimap_Include(&box, corners[corner]);
		}
		TrackMinimap_Mark(mask, box, corners, NULL, 0);
	}
	/* Under the surfaces a thinner route only bridges their gaps. */
	float radius = (surfaces ? TRACK_MINIMAP_BRIDGE_WIDTH : TRACK_MINIMAP_ROUTE_WIDTH) / 2;
	for (int i = 0; i < geometry->routeCount; i++)
	{
		struct TrackMinimapLine line = {TrackMinimap_Project(&projection, geometry->route[i].a),
		                                TrackMinimap_Project(&projection, geometry->route[i].b)};
		struct TrackMinimapBounds box = {{INFINITY, INFINITY}, {-INFINITY, -INFINITY}};
		TrackMinimap_Include(&box, line.a);
		TrackMinimap_Include(&box, line.b);
		TrackMinimap_Mark(mask, box, NULL, &line, radius);
	}
	TrackMinimap_Resolve(mask, &map->map);
	TrackMinimap_SetWorld(map, &projection);
	free(mask);
	return true;
}

bool NativeTrackMinimap_Generate(struct NativeTrackMinimap maps[NATIVE_TRACK_MINIMAP_STYLES], const void *lev, size_t size,
                                 NativeTrackMinimapSlowTerrain isSlow)
{
	size_t payload = 0;
	const unsigned char *base = maps != NULL && isSlow != NULL ? NativeTrackValidate_LevPayload(lev, size, &payload) : NULL;
	if (base == NULL)
	{
		return false;
	}
	struct TrackMinimapGeometry *geometry = calloc(1, sizeof(*geometry));
	bool ok = geometry != NULL && TrackMinimap_ReadRoute(geometry, base, payload) &&
	          TrackMinimap_ReadSurfaces(geometry, base, payload, isSlow) && TrackMinimap_KeepRoutePieces(geometry);
	for (int style = 0; ok && style < NATIVE_TRACK_MINIMAP_STYLES; style++)
	{
		ok = TrackMinimap_Draw(geometry, style, &maps[style]);
	}
	if (geometry != NULL)
	{
		free(geometry->quads);
	}
	free(geometry);
	return ok;
}

/* The file is the magic, a version, then per style a header and one byte per pixel. */
struct TrackMinimapHeader
{
	uint16_t width, height, mode;
	int16_t world[4];
};

#define TRACK_MINIMAP_FILE_LIMIT \
	(8 + NATIVE_TRACK_MINIMAP_STYLES * (sizeof(struct TrackMinimapHeader) + TRACK_MINIMAP_BOX_WIDTH * TRACK_MINIMAP_BOX_HEIGHT))

bool NativeTrackMinimap_Save(const char *path, const struct NativeTrackMinimap maps[NATIVE_TRACK_MINIMAP_STYLES])
{
	char temporary[TRACK_MINIMAP_PATH_BYTES];
	int length = path != NULL && maps != NULL ? snprintf(temporary, sizeof(temporary), "%s.tmp", path) : -1;
	unsigned char *bytes = length > 0 && (size_t)length < sizeof(temporary) ? malloc(TRACK_MINIMAP_FILE_LIMIT) : NULL;
	if (bytes == NULL)
	{
		return false;
	}
	const uint32_t version = TRACK_MINIMAP_FILE_VERSION;
	memcpy(bytes, s_trackMinimapMagic, 4);
	memcpy(bytes + 4, &version, 4);
	size_t at = 8;
	for (int style = 0; style < NATIVE_TRACK_MINIMAP_STYLES; style++)
	{
		const struct NativeTrackMinimap *map = &maps[style];
		struct TrackMinimapHeader header = {(uint16_t)map->map.width, (uint16_t)map->map.height, (uint16_t)map->mode,
		                                    {map->worldStartX, map->worldStartY, map->worldEndX, map->worldEndY}};
		memcpy(bytes + at, &header, sizeof(header));
		at += sizeof(header);
		for (int y = 0; y < map->map.height; y++)
		{
			for (int x = 0; x < map->map.width; x++)
			{
				bytes[at++] = map->map.pixels[y * NATIVE_TRACK_MAP_TEXTURE_SIZE + x] != 0;
			}
		}
	}
	/* Written aside first, so a failed save keeps the previous file. */
	bool saved = SDL_SaveFile(temporary, bytes, at) && SDL_RenamePath(temporary, path);
	if (!saved)
	{
		SDL_RemovePath(temporary);
	}
	free(bytes);
	return saved;
}

static bool TrackMinimap_Parse(const unsigned char *bytes, size_t size, int wanted, struct NativeTrackMinimap *map)
{
	uint32_t version;
	if (size < 8 || memcmp(bytes, s_trackMinimapMagic, 4) != 0)
	{
		return false;
	}
	memcpy(&version, bytes + 4, 4);
	size_t at = 8;
	for (int style = 0; version == TRACK_MINIMAP_FILE_VERSION && style <= wanted; style++)
	{
		struct TrackMinimapHeader header;
		if (size - at < sizeof(header))
		{
			return false;
		}
		memcpy(&header, bytes + at, sizeof(header));
		at += sizeof(header);
		if (header.width == 0 || header.width > TRACK_MINIMAP_BOX_WIDTH || header.height < 2 || header.height > TRACK_MINIMAP_BOX_HEIGHT ||
		    header.mode >= UI_MAP_MODES || header.world[2] <= header.world[0] || header.world[3] <= header.world[1] ||
		    size - at < (size_t)header.width * header.height)
		{
			return false;
		}
		if (style < wanted)
		{
			at += (size_t)header.width * header.height;
			continue;
		}
		memset(map, 0, sizeof(*map));
		map->map.width = header.width;
		map->map.height = header.height;
		map->map.topHeight = header.height / 2;
		map->mode = header.mode;
		map->worldStartX = header.world[0];
		map->worldStartY = header.world[1];
		map->worldEndX = header.world[2];
		map->worldEndY = header.world[3];
		for (int y = 0; y < header.height; y++)
		{
			for (int x = 0; x < header.width; x++)
			{
				map->map.pixels[y * NATIVE_TRACK_MAP_TEXTURE_SIZE + x] = bytes[at++] != 0 ? TRACK_MINIMAP_WHITE : 0;
			}
		}
		return true;
	}
	return false;
}

bool NativeTrackMinimap_Read(const char *path, enum NativeTrackMinimapStyle style, struct NativeTrackMinimap *map)
{
	SDL_PathInfo info;
	if (path == NULL || map == NULL || style < 0 || style >= NATIVE_TRACK_MINIMAP_STYLES || !SDL_GetPathInfo(path, &info) ||
	    info.size > TRACK_MINIMAP_FILE_LIMIT)
	{
		return false;
	}
	size_t size;
	unsigned char *bytes = SDL_LoadFile(path, &size);
	bool ok = bytes != NULL && TrackMinimap_Parse(bytes, size, style, map);
	SDL_free(bytes);
	return ok;
}

static bool TrackMinimap_Path(const struct NativeTrackMetadata *track, char *path, size_t size)
{
	return NativeTrackLibrary_TrackPath(track, NATIVE_TRACK_MINIMAP_FILE, path, size) != 0;
}

bool NativeTrackMinimap_GenerateTrack(const struct NativeTrackMetadata *track, NativeTrackMinimapSlowTerrain isSlow)
{
	char path[TRACK_MINIMAP_PATH_BYTES];
	if (track == NULL || !TrackMinimap_Path(track, path, sizeof(path)))
	{
		return false;
	}
	size_t size = 0;
	unsigned char *lev = SDL_LoadFile(track->levPath, &size);
	struct NativeTrackMinimap *maps = calloc(NATIVE_TRACK_MINIMAP_STYLES, sizeof(*maps));
	bool ok = lev != NULL && maps != NULL && NativeTrackMinimap_Generate(maps, lev, size, isSlow) && NativeTrackMinimap_Save(path, maps);
	free(maps);
	SDL_free(lev);
	return ok;
}

static bool TrackMinimap_LoadOriginal(const struct NativeTrackMetadata *track, struct NativeTrackMap *map)
{
	size_t levSize = 0, vrmSize = 0;
	unsigned char *lev = SDL_LoadFile(track->levPath, &levSize);
	unsigned char *vrm = lev != NULL ? SDL_LoadFile(track->vrmPath, &vrmSize) : NULL;
	bool ok = vrm != NULL && NativeTrackMap_Decode(map, lev, levSize, vrm, vrmSize);
	SDL_free(lev);
	SDL_free(vrm);
	return ok;
}

bool NativeTrackMinimap_LoadGenerated(const struct NativeTrackMetadata *track, enum NativeTrackMapChoice choice,
                                      struct NativeTrackMinimap *map)
{
	char path[TRACK_MINIMAP_PATH_BYTES];
	if (track == NULL || map == NULL || choice == NATIVE_TRACK_MAP_ORIGINAL || !TrackMinimap_Path(track, path, sizeof(path)))
	{
		return false;
	}
	enum NativeTrackMinimapStyle style = choice == NATIVE_TRACK_MAP_SIMPLE ? NATIVE_TRACK_MINIMAP_SIMPLE : NATIVE_TRACK_MINIMAP_DETAILED;
	return NativeTrackMinimap_Read(path, style, map);
}

bool NativeTrackMinimap_Load(const struct NativeTrackMetadata *track, enum NativeTrackMapChoice choice, struct NativeTrackMap *map)
{
	if (track == NULL || map == NULL)
	{
		return false;
	}
	if (choice == NATIVE_TRACK_MAP_ORIGINAL)
	{
		return TrackMinimap_LoadOriginal(track, map);
	}
	struct NativeTrackMinimap *generated = malloc(sizeof(*generated));
	bool ok = generated != NULL && NativeTrackMinimap_LoadGenerated(track, choice, generated);
	if (ok)
	{
		*map = generated->map;
	}
	free(generated);
	return ok;
}

bool NativeTrackMinimap_LoadChosen(const struct NativeTrackMetadata *track, struct NativeTrackMap *map)
{
	return track != NULL && (NativeTrackMinimap_Load(track, track->minimap, map) ||
	                         NativeTrackMinimap_Load(track, NATIVE_TRACK_MAP_ORIGINAL, map));
}

bool NativeTrackMinimap_Prepare(const struct NativeTrackMetadata *track, NativeTrackMinimapSlowTerrain isSlow)
{
	struct NativeTrackMinimap *existing = malloc(sizeof(*existing));
	bool usable = existing != NULL && NativeTrackMinimap_LoadGenerated(track, NATIVE_TRACK_MAP_DETAILED, existing) &&
	              NativeTrackMinimap_LoadGenerated(track, NATIVE_TRACK_MAP_SIMPLE, existing);
	free(existing);
	if (usable || !NativeTrackMinimap_GenerateTrack(track, isSlow))
	{
		return false;
	}
	struct NativeTrackMap *original = malloc(sizeof(*original));
	if (original != NULL && track->minimap == NATIVE_TRACK_MAP_ORIGINAL && !TrackMinimap_LoadOriginal(track, original))
	{
		NativeTrackLibrary_SetMinimap(track, NATIVE_TRACK_MAP_DETAILED);
	}
	free(original);
	return true;
}
