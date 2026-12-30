#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#include "Xbox360Motion.hpp"
#include "Xbox360Camera.hpp"
#include "Xbox360MiscBin.hpp"
#include "Xbox360MiscDat.hpp"
#include "Xbox360Mark.hpp"
#include "Xbox360PlayerBin.hpp"
#include "Xbox360Model.hpp"
#include "Xbox360PlayerTexture.hpp"
#include "Xbox360StageBin.hpp"
#include "Xbox360StageExtras.hpp"
#include "Xbox360Map.hpp"
#include "Xbox360Garage.hpp"
#include "Xbox360Icons.hpp"
#include "Xbox360MissionDat.hpp"
#include "Xbox360MissionBin.hpp"
#include "Xbox360Objects.hpp"
#include "Xbox360Enemy.hpp"
#include "Xbox360Effect.hpp"
#include "Xbox360CollisionTree.hpp"
#include "Xbox360BootResources.hpp"
#include "Xbox360Cache.hpp"
#include "Xbox360Demo.hpp"
#include <memory>
#endif
#include <string.h>
#include "WideFiles.hpp"
#include "../Core/KeyframeAnimation.hpp"
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#include "PlayerFile.hpp"
#include "PlayerFileLoaders.hpp"
#include "MapStageLoaders.hpp"
#include "FileTypeReaders.hpp"
#include "EffectAndStageObjFiles.hpp"
#include "../Menu/CUncoveredPauseMenu.hpp"
#include "../Graffiti/CGraffitiMenu.hpp"
#include "../Mission/CMission.hpp"
#include "../Core/CBatchBuffer.hpp"
#include "MissionDatFile.hpp"
#include "../Core/CTextureSlots.hpp"
#endif

#ifndef JET2_XBOX360_TARGET
// Structures built from a file's bytes. WideOwn records them, and WideBlockFreed, called on every free by the host,
// deletes them with the file's block. The list is sorted by address in the file, so a block's entries are one run.
// s_low and s_high let most frees return without taking the lock.
struct WideBuilt {
	size_t  inFile;
	void *  built;
};
static WideBuilt *      s_built = NULL;
static UINT             s_count = 0;
static UINT             s_capacity = 0;
static volatile size_t  s_low = (size_t)-1;
static volatile size_t  s_high = 0;
static volatile LONG    s_lock = 0;

static void WideLock(void) {
	while (InterlockedExchange(&s_lock, 1) != 0) {
		Sleep(0);
	}
}
static void WideUnlock(void) {
	InterlockedExchange(&s_lock, 0);
}

// Index of the first entry at or above address
static UINT WideFirstAt(size_t address) {
	UINT lo = 0, hi = s_count;
	while (lo < hi) {
		UINT mid = (lo + hi) / 2;
		if (s_built[mid].inFile < address) {
			lo = mid + 1;
		} else {
			hi = mid;
		}
	}
	return lo;
}

static void WideBounds(void) {
	s_low = s_count ? s_built[0].inFile : (size_t)-1;
	s_high = s_count ? s_built[s_count - 1].inFile : 0;
}

void WideOwn(const void * inFile, void * built) {
	if (built == NULL) {
		return;
	}
	void * old = NULL;   // the outgrown list, freed after unlocking because the free calls WideBlockFreed
	WideLock();
	if (s_count == s_capacity) {
		UINT capacity = s_capacity ? s_capacity * 2 : 1024;
		WideBuilt * list = (WideBuilt *)operator new(capacity * sizeof(WideBuilt));
		if (s_count != 0) {
			memcpy(list, s_built, s_count * sizeof(WideBuilt));
		}
		old = s_built;
		s_built = list;
		s_capacity = capacity;
	}
	UINT at = WideFirstAt((size_t)inFile);
	memmove(s_built + at + 1, s_built + at, (s_count - at) * sizeof(WideBuilt));
	s_built[at].inFile = (size_t)inFile;
	s_built[at].built = built;
	s_count++;
	WideBounds();
	WideUnlock();
	operator delete(old);
}

extern "C" void HostMissionBuiltFreed(void * built);   // host/watch.cpp: logs it if a mission still uses it

void WideBlockFreed(void * block, size_t size) {
	size_t from = (size_t)block;
	if (from > s_high || from + size <= s_low || size == 0) {
		return;
	}
	for (;;) {
		// take up to 64 at a time and free them unlocked, because each free calls this again
		void * batch[64];
		UINT taken = 0;
		WideLock();
		UINT first = WideFirstAt(from);
		UINT end = first;
		while (end < s_count && taken < 64 && s_built[end].inFile - from < size) {
			batch[taken++] = s_built[end++].built;
		}
		if (taken != 0) {
			memmove(s_built + first, s_built + end, (s_count - end) * sizeof(WideBuilt));
			s_count -= taken;
			WideBounds();
		}
		WideUnlock();
		for (UINT i = 0; i < taken; i++) {
			HostMissionBuiltFreed(batch[i]);
			operator delete(batch[i]);
		}
		if (taken < 64) {
			return;
		}
	}
}


// Sul desktop il wrapper CRT chiama WideBlockFreed anche per operator delete.
void WideOwnSized(const void * inFile, void * built, size_t) {
	WideOwn(inFile, built);
}
#endif // JET2_XBOX360_TARGET: host/xbox360/wide_ownership.cpp

// A model can have more meshes than its motion has bones (the people in 31,20 that scatter: 11 meshes, 3 bones).
// DrawMeshTreeAtKeys reads a record per mesh, so add empty ones that leave the extra meshes in place. Without them it
// reads past the end and crashes.
static const UINT SPARE_BONES = 32;

// Fills motion, which needs room after it for the bones and SPARE_BONES empty records. The key arrays stay in the
// file.
static void WideBuildMotion(Motion * motion, const MotionDisc * disc) {
	UINT bones = disc->bones;
	const BYTE * base = (const BYTE *)disc;
	BoneKeys * keys = (BoneKeys *)(motion + 1);
	const BoneKeysDisc * in = (const BoneKeysDisc *)(base + disc->keys);
	motion->channels = disc->channels;
	motion->bones = (BYTE)bones;
	motion->frames = (short)disc->frames;
	motion->keys = keys;
	for (UINT i = 0; i < bones; i++) {
		keys[i].channels = in[i].channels;
		keys[i].arrays.translation = (D3DVECTOR *)(base + in[i].translation);
		keys[i].arrays.rotation = (AngleTriple *)(base + in[i].rotation);
		keys[i].arrays.scale = (D3DVECTOR *)(base + in[i].scale);
	}
	memset(keys + bones, 0, SPARE_BONES * sizeof(BoneKeys));
}

Motion * WideLoadMotion(const MotionDisc * disc) {
	if (disc == NULL) {
		return NULL;
	}
	Motion * motion = (Motion *)operator new(sizeof(Motion) + (disc->bones + SPARE_BONES) * sizeof(BoneKeys));
	if (motion == NULL) {
		return NULL;
	}
	WideBuildMotion(motion, disc);
	WideOwn(disc, motion);
	return motion;
}

Motion * WideLoadMotionCopy(const void * data, UINT size) {
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	return jet2::xbox360::disc::build_motion_copy<Motion, BoneKeys, D3DVECTOR, AngleTriple>(data, size);
#else
	if (data == NULL || size < sizeof(MotionDisc)) {
		return NULL;
	}
	UINT bones = ((const MotionDisc *)data)->bones;
	size_t head = (sizeof(Motion) + (bones + SPARE_BONES) * sizeof(BoneKeys) + 15) & ~(size_t)15;
	BYTE * block = (BYTE *)operator new(head + size);
	if (block == NULL) {
		return NULL;
	}
	memcpy(block + head, data, size);
	WideBuildMotion((Motion *)block, (const MotionDisc *)(block + head));
	return (Motion *)block;
#endif
}

// I chiamanti con lunghezza esplicita possono costruire una copia nativa su PowerPC.
Motion * WideLoadMotionSized(const MotionDisc * disc, UINT size) {
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	Motion * result = WideLoadMotionCopy(disc, size);
	if (result != NULL) WideOwn(disc, result);
	return result;
#else
	(void)size;
	return WideLoadMotion(disc);
#endif
}

static void WideVectorKeys(CameraKeyVector * out, const CameraKeyVectorDisc * in, UINT count) {
	for (UINT i = 0; i < count; i++) {
		out[i].time = in[i].time;
		out[i].value.x = in[i].x;
		out[i].value.y = in[i].y;
		out[i].value.z = in[i].z * -1.0f;
	}
}

// One block for the CameraAnim, its CameraPath and the position and direction keys
CameraAnim * WideLoadCamera(const CameraDisc * disc) {
	if (disc == NULL) {
		return NULL;
	}
	if (disc->version != 0x1C1) {
		OutputDebugStringA("only 4-parameter camera motions are supported");
		return NULL;
	}
	const BYTE * base = (const BYTE *)disc;
	const CameraPathDisc * in = (const CameraPathDisc *)(base + disc->path);
	UINT positions = in->positionCount;
	UINT directions = in->targetCount;
	BYTE * block = (BYTE *)operator new(sizeof(CameraAnim) + sizeof(CameraPath) + ((size_t)positions + directions) * sizeof(CameraKeyVector));
	if (block == NULL) {
		return NULL;
	}
	CameraAnim * anim = (CameraAnim *)block;
	CameraPath * path = (CameraPath *)(anim + 1);
	CameraKeyVector * positionKeys = (CameraKeyVector *)(path + 1);
	CameraKeyVector * directionKeys = positionKeys + positions;
	anim->path = path;
	anim->frames = disc->frames;
	if (positions != 0) {
		WideVectorKeys(positionKeys, (const CameraKeyVectorDisc *)(base + in->position), positions);
		path->position = positionKeys;
	} else {
		path->position = (CameraKeyVector *)(base + in->position);
	}
	if (directions != 0) {
		WideVectorKeys(directionKeys, (const CameraKeyVectorDisc *)(base + in->direction), directions);
		path->target = directionKeys;
	} else {
		path->target = (CameraKeyVector *)(base + in->direction);
	}
	path->roll = (CameraKeyValue *)(base + in->angleA);
	path->fov = (CameraKeyValue *)(base + in->angleB);
	path->positionCount = positions;
	path->targetCount = directions;
	path->rollCount = in->angleACount;
	path->fovCount = in->angleBCount;
	WideOwn(disc, anim);
	return anim;
}

CameraAnim * WideLoadCameraSized(const CameraDisc * disc, UINT entrySize, UINT prefixSize) {
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	if (entrySize < prefixSize) return NULL;
	CameraAnim * result = jet2::xbox360::disc::build_camera_copy<CameraAnim, CameraPath, CameraKeyVector, CameraKeyValue>(disc, entrySize - prefixSize);
	if (result != NULL) WideOwn(disc, result);
	return result;
#else
	(void)entrySize;
	(void)prefixSize;
	return WideLoadCamera(disc);
#endif
}

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
bool WideParsePlayerBin(const void * data, UINT size, PlayerStatsBlock * &stats, PlayerTables * &tables,
	Motion * (&motions)[0x149], CameraAnim * (&cameras)[4]) {
	static_assert(offsetof(PlayerStatsBlock, collider)==0xB40 && offsetof(ColliderSphere, parts)==0);
	static_assert(offsetof(FrameFlagLists, count)==0x1F0 && sizeof(PlayerFlagList)==16);
	static_assert(offsetof(PlayerFlagList, flags)==4);
	static_assert(offsetof(PlayerStatsBlock, animationParts)==0xB58 && sizeof(PlayerStatsBlock)==0x2D68);
	static_assert(offsetof(PlayerTables, frameFlagLists)==0x900 && sizeof(PlayerTables)==0xAF4);
	static_assert(sizeof(ColliderSpherePart)==0x24);
	return jet2::xbox360::disc::load_player_bin<Motion, BoneKeys, D3DVECTOR, AngleTriple,
		CameraAnim, CameraPath, CameraKeyVector, CameraKeyValue>(data,size,stats,tables,motions,cameras,
		[](const void * source, void * built, size_t bytes=0) {
			if (bytes) WideOwnSized(source,built,bytes); else WideOwn(source,built);
		});
}
bool WideParseMiscBin(const void * data, UINT size, Motion * (&motions)[9], CameraAnim * (&cameras)[5]) {
	return jet2::xbox360::disc::load_misc_animations<Motion, BoneKeys, D3DVECTOR, AngleTriple,
		CameraAnim, CameraPath, CameraKeyVector, CameraKeyValue>(data, size, motions, cameras,
		[](const void * source, void * built) { WideOwn(source, built); });
}
#endif

#include <xtl.h>

#include "../Effect/CLensFlare.hpp"   // ModelNode, ModelMeshPart, MeshDescription, PackedMaterial
#include "../Mission/RacePathManager.hpp"   // StageVisuals, StageVisual, StageObjectGroup, StageObject
#include "../Stage/CSysColiManager.hpp"   // Collisions, GrindPath
#include <map>

static inline UINT Rd32(const BYTE * p) {
	UINT v;
	memcpy(&v, p, 4);
	return v;
}


ModelNodes::ModelNodes(const void * table, const void * models) {
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	converted = NULL;
#endif
	build(table, models);
}

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
ModelNodes::ModelNodes(const void * section, size_t size) {
	nodes = NULL;
	converted = jet2::xbox360::disc::copy_model_section(section, size);
	if (converted == NULL) return;
	build(converted, (BYTE *)converted + 16);
}
#endif

void ModelNodes::build(const void * table, const void * models) {
	const BYTE * base = (const BYTE *)models;
	UINT count = Rd32((const BYTE *)table + 4);
	nodes = NULL;
	if (count == 0) {
		return;
	}
	// Count the headers and parts
	UINT headers = 0, partTotal = 0;
	for (UINT i = 0; i < count; i++) {
		ModelNodeDisc d;
		memcpy(&d, base + i * sizeof(ModelNodeDisc), sizeof(d));
		if (d.model != 0) {
			headers++;
		}
		if (d.parts != 0) {
			partTotal += d.partCount;
		}
	}
	BYTE * block = (BYTE *)operator new(count * sizeof(ModelNode) + headers * sizeof(MeshDescription) + partTotal * sizeof(ModelMeshPart));
	if (block == NULL) return;
	ModelNode * out = (ModelNode *)block;
	MeshDescription * descs = (MeshDescription *)(out + count);
	ModelMeshPart * parts = (ModelMeshPart *)(descs + headers);
	nodes = out;
	for (UINT i = 0; i < count; i++, out++) {
		ModelNodeDisc d;
		memcpy(&d, base + i * sizeof(ModelNodeDisc), sizeof(d));
		if (d.model != 0) {
			MeshDescriptionDisc h;
			memcpy(&h, base + d.model, sizeof(h));
			descs->vertices = (BYTE *)(base + h.vertices);
			descs->vertexCount = h.vertexCount;
			descs->flags = h.flags;
			descs->stride = h.stride;
			descs->indices = (WORD *)(base + h.indices);
			descs->indexCount = h.indexCount;
			descs->primitiveKind = h.primitiveKind;
			descs->unused_0x1C = h.unused1C;
			out->model = descs++;
		} else {
			out->model = NULL;
		}
		out->textures = d.textures != 0 ? (PackedMaterial *)(base + d.textures) : NULL;
		out->unused_0x08 = d.unused08;
		out->partTextureIndex = d.partTextureIndex;
		memcpy(&out->sphere, d.sphere, sizeof(d.sphere));
		memcpy(&out->matrix, d.matrix, sizeof(d.matrix));
		// Only accept offsets of nodes in the array
		out->child = (d.child != 0 && d.child % sizeof(ModelNodeDisc) == 0 && d.child / sizeof(ModelNodeDisc) < count) ? nodes + d.child / sizeof(ModelNodeDisc) : NULL;
		out->sibling = (d.sibling != 0 && d.sibling % sizeof(ModelNodeDisc) == 0 && d.sibling / sizeof(ModelNodeDisc) < count) ? nodes + d.sibling / sizeof(ModelNodeDisc) : NULL;
		out->unused_0x68 = d.unused68;
		out->textureCount = d.textureCount;
		out->partCount = d.partCount;
		if (d.parts == 0) {
			out->parts = NULL;
		} else if (d.partCount == 0) {
			out->parts = (ModelMeshPart *)(base + d.parts);   // never read: a node without parts is drawn whole
		} else {
			out->parts = parts;
			for (UINT j = 0; j < d.partCount; j++, parts++) {
				ModelPartDisc p;
				memcpy(&p, base + d.parts + j * sizeof(ModelPartDisc), sizeof(p));
				parts->triangles = p.triangles;
				parts->firstIndex = p.firstIndex;
				parts->unused_0x08 = p.vertexStart;
				parts->partTextureIndex = p.partTextureIndex;
				parts->texture = p.texture;
				parts->unused_0x14 = p.unused14;
				parts->unused_0x18 = p.unused18;
				parts->partSphere = (p.sphere == 0xFFFFFFFF || p.sphere == 0xCDCDCDCD || p.sphere == 0) ? NULL : (D3DVECTOR4 *)(base + p.sphere);
			}
		}
		out->pad_0x78[0] = d.pad78[0];
		out->pad_0x78[1] = d.pad78[1];
	}

}

ModelNodes::~ModelNodes() {
	if (nodes != NULL) {
		operator delete(nodes);
	}
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	if (converted != NULL) operator delete(converted);
#endif
}

// These are used straight from the file, so the sizes must match
static_assert(sizeof(StageObject) == sizeof(StageObjectDisc), "StageObject");
static_assert(sizeof(StageSubRegion) == 0x90, "StageSubRegion");
static_assert(sizeof(ColourZone) == 0x40, "ColourZone");
static_assert(sizeof(DirectionZone) == 0x30, "DirectionZone");
static_assert(sizeof(LightZone) == 0x80, "LightZone");
static_assert(sizeof(CollisionTriangle) == sizeof(CollisionTriangleDisc), "CollisionTriangle");
static_assert(sizeof(GrindPathNode) == sizeof(GrindPathNodeDisc), "GrindPathNode");
static_assert(sizeof(D3DVECTOR) == 12, "D3DVECTOR");
static_assert(sizeof(AABB) == 24, "AABB");

template <class T> static inline void RdDisc(T * out, const BYTE * base, UINT offset) {
	memcpy(out, base + offset, sizeof(T));
}

// One block: Collisions, its groups, then every group's models
static BYTE * BuildCollisions(const BYTE * base) {
	CollisionsDisc c;
	RdDisc(&c, base, 0);
	UINT sets = c.sets != 0 ? c.count : 0;
	UINT models = 0;
	for (UINT i = 0; i < sets; i++) {
		CollisionModelGroupDisc s;
		RdDisc(&s, base, c.sets + i * sizeof(s));
		if (s.models != 0) {
			models += s.modelCount;
		}
	}
	BYTE * block = (BYTE *)operator new(sizeof(Collisions) + sets * sizeof(CollisionModelGroup) + models * sizeof(CollisionModel));
	Collisions * out = (Collisions *)block;
	CollisionModelGroup * outSets = (CollisionModelGroup *)(out + 1);
	CollisionModel * outModels = (CollisionModel *)(outSets + sets);
	out->groupCnt = c.count;
	memcpy(out->pad_0x08, c.pad08, sizeof(c.pad08));
	out->groups = c.sets != 0 ? outSets : NULL;
	for (UINT i = 0; i < sets; i++) {
		CollisionModelGroupDisc s;
		RdDisc(&s, base, c.sets + i * sizeof(s));
		CollisionModelGroup * set = &outSets[i];
		memcpy(&set->bounds, s.bounds, sizeof(s.bounds));
		set->modelCnt = s.modelCount;
		if (s.models == 0) {
			set->models = NULL;
		} else if (s.modelCount == 0) {
			set->models = (CollisionModel *)(base + s.models);   // an empty array, never read
		} else {
			set->models = outModels;
			for (UINT j = 0; j < s.modelCount; j++, outModels++) {
				CollisionModelDisc m;
				RdDisc(&m, base, s.models + j * sizeof(m));
				memcpy(&outModels->bounds, m.bounds, sizeof(m.bounds));
				memcpy(outModels->transform, m.transform, sizeof(m.transform));
				outModels->vertices = m.vertices != 0 ? (D3DVECTOR *)(base + m.vertices) : NULL;
				outModels->vertexCnt = m.vertexCount;
				outModels->triangles = m.triangles != 0 ? (CollisionTriangle *)(base + m.triangles) : NULL;
				outModels->triangleCnt = m.triangleCount;
				outModels->unused_0x68 = m.unused68;
				outModels->unused_0x6C = m.unused6C;
			}
		}
	}
	return block;
}

// One block: 0x400 GrindPathGroups, their arrays of path pointers, then each distinct path once
static BYTE * BuildRails(const BYTE * base, UINT limit) {
	RailsDisc r;
	RdDisc(&r, base, 0);
	const UINT cells = 0x400;
	typedef decltype(GrindPathGroup::grindPaths) SlotArray;
	std::map<UINT, GrindPath *> paths;   // by offset in the file
	UINT slots = 0;
	for (UINT i = 0; i < cells; i++) {
		RailListDisc l;
		RdDisc(&l, base, r.lists + i * sizeof(l));
		if (l.items != 0) {
			slots += l.count;
			for (UINT j = 0; j < l.count; j++) {
				paths[Rd32(base + l.items + j * 4)] = NULL;
			}
		}
	}
	BYTE * block = (BYTE *)operator new(cells * sizeof(GrindPathGroup) + slots * sizeof(*((GrindPathGroup *)0)->grindPaths) + paths.size() * sizeof(GrindPath));
	GrindPathGroup * out = (GrindPathGroup *)block;
	SlotArray outSlots = (SlotArray)(out + cells);
	GrindPath * outPaths = (GrindPath *)(outSlots + slots);
	for (std::map<UINT, GrindPath *>::iterator it = paths.begin(); it != paths.end(); ++it) {
		GrindPathDisc d;
		RdDisc(&d, base, it->first);
		GrindPath * path = outPaths++;
		// the original takes offsets at or past the limit as already relocated
		path->nodes = d.nodes < limit ? (GrindPathNode *)(base + d.nodes) : NULL;
		path->nodeCnt = d.nodeCount;
		path->flags = d.flags;
		memcpy(&path->bounds, d.bounds, sizeof(d.bounds));
		it->second = path;
	}
	for (UINT i = 0; i < cells; i++) {
		RailListDisc l;
		RdDisc(&l, base, r.lists + i * sizeof(l));
		out[i].cnt = l.count;
		if (l.items == 0) {
			out[i].grindPaths = NULL;
		} else if (l.count == 0) {
			out[i].grindPaths = (SlotArray)(base + l.items);   // an empty array, never read
		} else {
			out[i].grindPaths = outSlots;
			for (UINT j = 0; j < l.count; j++) {
				*outSlots++ = paths[Rd32(base + l.items + j * 4)];
			}
		}
	}
	return block;
}

// One block: StageVisuals, its object groups, then its regions
static BYTE * BuildVisuals(const BYTE * base) {
	VisualsDisc v;
	RdDisc(&v, base, 0);
	BYTE * block = (BYTE *)operator new(sizeof(StageVisuals) + v.count * (sizeof(StageObjectGroup) + sizeof(StageVisual)));
	StageVisuals * out = (StageVisuals *)block;
	StageObjectGroup * groups = (StageObjectGroup *)(out + 1);
	StageVisual * regions = (StageVisual *)(groups + v.count);
	out->count = v.count;
	out->groups.p = v.count != 0 ? (void *)groups : (void *)(base + v.groups);
	out->regions.p = v.count != 0 ? (void *)regions : (void *)(base + v.regions);
	for (UINT i = 0; i < v.count; i++) {
		ObjectGroupDisc g;
		RdDisc(&g, base, v.groups + i * sizeof(g));
		groups[i].objects.p = (void *)(base + g.objects);
		groups[i].count = g.count;
		StageVisualDisc d;
		RdDisc(&d, base, v.regions + i * sizeof(d));
		StageVisual * r = &regions[i];
		memcpy(r->bounds, d.bounds, sizeof(d.bounds));
		r->subs.p = (void *)(base + d.subs);
		r->subCount = d.subCount;
		r->visible.p = (void *)(base + d.visible);
		r->visibleCount = d.visibleCount;
		memcpy(&r->direction, d.direction, sizeof(d.direction));
		r->colour = d.colour;
		r->shadowSpecular1 = d.specular1;
		r->colour2 = d.colour2;
		r->shadowSpecular2 = d.specular2;
		memcpy(&r->direction2, d.direction2, sizeof(d.direction2));
		r->lightColour = d.lightColour;
		r->ambient = d.ambient;
		r->value = d.value;
		r->fogEnable = d.fogEnable;
		memcpy(r->fog, d.fog, sizeof(d.fog));
		r->fogDensity = d.fogDensity;
		r->key100Index = d.key100Index;
		r->key101Index = d.key101Index;
		r->directionZones.p = (void *)(base + d.directionZones);
		r->directionZoneCount = d.directionZoneCount;
		r->colourZones.p = (void *)(base + d.colourZones);
		r->colourZoneCount = d.colourZoneCount;
		r->colourZones2.p = (void *)(base + d.colourZones2);
		r->colourZoneCount2 = d.colourZoneCount2;
		r->lightZones.p = (void *)(base + d.lightZones);
		r->lightZoneCount = d.lightZoneCount;
		r->animGroup = d.missionValue;
		memcpy(r->pad_0x114, d.pad114, sizeof(d.pad114));
	}
	return block;
}

StageBuilt::StageBuilt(const void * file) {
	const BYTE * f = (const BYTE *)file;
	StageHeaderDisc h;
	RdDisc(&h, f, 0);
	collisions = NULL;
	railLists = NULL;
	visuals = NULL;
	blocks[0] = BuildCollisions(f + h.collisions);
	collisions = (Collisions *)blocks[0];
	blocks[1] = BuildRails(f + h.rails, h.railOffsetLimit);
	railLists = (GrindPathGroup *)blocks[1];
	blocks[2] = BuildVisuals(f + h.visuals);
	visuals = (StageVisuals *)blocks[2];
}

StageBuilt::~StageBuilt() {
	for (int i = 0; i < 3; i++) {
		operator delete(blocks[i]);
	}
}

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
StageBin * WideLoadStageBin(const void * data, size_t size) {
	std::unique_ptr<void,void(*)(void*)> native(jet2::xbox360::disc::copy_stage_bin(data,size),
		[](void * p){operator delete(p);});
	if (!native) return NULL;
	StageBin * stage = new StageBin(native.get());
	if (!stage) return NULL;
	stage->ownedStageFile = native.release();
	return stage;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
namespace {
template<class Model, size_t N>
void DropPlayerDatGroup(Model * (&models)[N], UINT * (&keys)[N]) {
	for (size_t i=0;i<N;++i) {
		delete models[i];
		operator delete(keys[i]);
	}
}
void DropPlayerDat(LoadedCharacter &c) {
	DropPlayerDatGroup(c.models,c.partTextures);
	DropPlayerDatGroup(c.gizaModels,c.gizaPartTextures);
	DropPlayerDatGroup(c.shadowModels,c.shadowPartTextures);
	DropPlayerDatGroup(c.clothModels,c.clothPartTextures);
	for (UINT i=0;i<c.textureCount;++i) g_textureSlots.ReleaseTexture(c.textureKeys[i]);
	if (c.ribbonTextureKeys[0]) g_textureSlots.ReleaseTexture(c.ribbonTextureKeys[0]);
}
template<class Model,size_t N>
bool EmptyPlayerDatGroup(Model * (&models)[N], UINT * (&keys)[N]) {
	for (size_t i=0;i<N;++i) if (models[i] || keys[i]) return false;
	return true;
}
template<class Model,size_t N>
void PublishPlayerDatGroup(Model * (&dstModels)[N],UINT * (&dstKeys)[N],
			     Model * (&srcModels)[N],UINT * (&srcKeys)[N]) {
	for (size_t i=0;i<N;++i) { dstModels[i]=srcModels[i]; dstKeys[i]=srcKeys[i]; }
}
struct PlayerDatRollback {
	LoadedCharacter staged{};
	bool committed=false;
	~PlayerDatRollback() { if (!committed) DropPlayerDat(staged); }
};
}
bool WideParsePlayerDat(const void * data, UINT size, LoadedCharacter * character) {
	using namespace jet2::xbox360::disc;
	if (!character || character->textureCount || character->ribbonTextureKeys[0] ||
		!EmptyPlayerDatGroup(character->models,character->partTextures) ||
		!EmptyPlayerDatGroup(character->gizaModels,character->gizaPartTextures) ||
		!EmptyPlayerDatGroup(character->shadowModels,character->shadowPartTextures) ||
		!EmptyPlayerDatGroup(character->clothModels,character->clothPartTextures)) return false;
	std::vector<PlayerDatRecord> records;
	if (!player_dat_records(data,size,records)) return false;
	std::vector<std::unique_ptr<ModelNodes>> built(records.size());
	PlayerDatRollback transaction;
	auto &c=transaction.staged;
	// Preflight completo prima di chiamare CModel::Create o acquisire texture.
	for (size_t i=0;i<records.size();++i) {
		const auto &r=records[i];
		if (r.kind==PlayerDatKind::PartKeys) {
			UINT * keys=copy_player_part_keys(r.data,r.size);
			if (!keys) return false;
			switch(r.section) {
			case 0:c.partTextures[r.index]=keys;break;
			case 2:c.gizaPartTextures[r.index]=keys;break;
			case 4:c.shadowPartTextures[r.index]=keys;break;
			case 6:c.clothPartTextures[r.index]=keys;break;
			}
		} else if (r.kind==PlayerDatKind::Model) {
			built[i].reset(new ModelNodes(r.data,r.size));
			if (!built[i] || !built[i]->nodes) return false;
		} else {
			PlayerTexturePlan plan{};
			if (!player_texture_plan(r.data,r.size,plan)) return false;
		}
	}
	// Stessi flags, Create/CreateWithOutline e partTextures del parser originale.
	for (size_t i=0;i<records.size();++i) {
		const auto &r=records[i];
		if (r.kind!=PlayerDatKind::Model) continue;
		auto j=r.index;
		auto nodes=built[i]->nodes;
		switch(r.section) {
		case 1: {
			auto model=c.models[j]=new CLayeredModel;
			if (!model) return false;
			model->flags |=2; model->flags &=~8;
			if (j!=0) model->flags |=4;
			model->CreateWithOutline(g_pMGameGLInterface,g_drawFactory,nodes);
			model->partTextures=c.partTextures[j];
			model->stage1Key=TextureKeyForKind(0); model->stage23Key=0x102; model->drawMode=5;
			break;
		}
		case 3: {
			auto model=c.gizaModels[j]=new CGizaModel;
			if (!model) return false;
			model->flags |=4;
			model->Create(g_pMGameGLInterface,g_drawFactory,nodes);
			model->partTextures=c.gizaPartTextures[j]; model->stage1Key=TextureKeyForKind(0);
			break;
		}
		case 5: {
			auto model=c.shadowModels[j]=new CShadowModel;
			if (!model) return false;
			model->flags |=2;
			model->Create(g_pMGameGLInterface,g_drawFactory,nodes);
			model->partTextures=c.shadowPartTextures[j];
			break;
		}
		case 7: {
			auto model=c.clothModels[j]=new CLayeredModel;
			if (!model) return false;
			model->flags |=2;
			model->CreateWithOutline(g_pMGameGLInterface,g_drawFactory,nodes);
			model->partTextures=c.clothPartTextures[j];
			model->stage1Key=TextureKeyForKind(0); model->stage23Key=0x102; model->drawMode=5; model->flags &=~8;
			break;
		}
		}
	}
	// Texture registrate per ultime, come nel parser originale. Il metodo
	// sized restituisce false se manca uno slot o se LoadTexture fallisce.
	for (const auto &r:records) if (r.kind==PlayerDatKind::Texture) {
		DWORD key=0;
		if (!g_textureSlots.ParseTextureSized(r.data,r.size,key)) return false;
		if (r.section==8) c.textureKeys[c.textureCount++]=key;
		else c.ribbonTextureKeys[0]=key;
	}
	PublishPlayerDatGroup(character->models,character->partTextures,c.models,c.partTextures);
	PublishPlayerDatGroup(character->gizaModels,character->gizaPartTextures,c.gizaModels,c.gizaPartTextures);
	PublishPlayerDatGroup(character->shadowModels,character->shadowPartTextures,c.shadowModels,c.shadowPartTextures);
	PublishPlayerDatGroup(character->clothModels,character->clothPartTextures,c.clothModels,c.clothPartTextures);
	character->textureCount=c.textureCount;
	memcpy(character->textureKeys,c.textureKeys,sizeof(c.textureKeys));
	character->ribbonTextureKeys[0]=c.ribbonTextureKeys[0];
	transaction.committed=true;
	return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
namespace {
struct RawDelete { void operator()(void * p) const { operator delete(p); } };
using OwnedMotion=std::unique_ptr<Motion,RawDelete>;
using OwnedKeys=std::unique_ptr<UINT,RawDelete>;
struct TextureRefs {
	std::vector<DWORD> keys;
	bool committed=false;
	~TextureRefs() { if (!committed) for(auto key:keys) g_textureSlots.ReleaseTexture(key); }
	bool acquire(const void * data,size_t size,DWORD &key) {
		if(!g_textureSlots.ParseTextureSized(data,size,key))return false;
		keys.push_back(key);return true;
	}
};
}
bool WideKeepBackdropMotions(StageBin * stage,void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!stage || stage->stageTBinBuf)return false;
	std::vector<StageExtraRecord> records;
	if(!stage_extra_records(data,size,true,records))return false;
	std::vector<OwnedMotion> built(records.size());
	for(size_t i=0;i<records.size();++i) {
		auto &r=records[i];
		if(stage->backdropMotions[r.group][r.index])return false;
		built[i].reset(WideLoadMotionCopy(r.data,r.size));
		if(!built[i])return false;
	}
	for(size_t i=0;i<records.size();++i) {
		auto &r=records[i];
		stage->backdropMotions[r.group][r.index]=built[i].release();
		WideOwn(r.data,stage->backdropMotions[r.group][r.index]);
	}
	stage->stageTBinBuf=data; // il distruttore libera il file dopo i model
	return true;
}

bool WideLoadStageExtras(StageBin * stage,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!stage || stage->extraTextureCount)return false;
	for(unsigned i=0;i<10;++i) {
		if(stage->key100Handles[i]||stage->key101Handles[i])return false;
		for(unsigned j=0;j<5;++j)if(stage->backdropModels[i][j]||stage->backdropPartTextures[i][j])return false;
	}
	std::vector<StageExtraRecord> records;
	if(!stage_extra_records(data,size,false,records))return false;
	OwnedKeys keys[10][5];
	std::unique_ptr<CModel> models[10][5];
	std::vector<std::unique_ptr<ModelNodes>> built(records.size());
	for(size_t i=0;i<records.size();++i){
		auto &r=records[i];
		if(r.kind==StageExtraKind::PartKeys){
			keys[r.group/2][r.index].reset(copy_player_part_keys(r.data,r.size));
			if(!keys[r.group/2][r.index])return false;
		}else if(r.kind==StageExtraKind::Model){
			built[i].reset(new ModelNodes(r.data,r.size));
			if(!built[i]||!built[i]->nodes)return false;
		}
	}
	for(size_t i=0;i<records.size();++i)if(records[i].kind==StageExtraKind::Model){
		auto &r=records[i];
		auto n=r.group/2,k=r.index;
		models[n][k].reset(new CModel);
		auto model=models[n][k].get();
		if(!model)return false;
		model->flags &=~2;model->flags |=8;
		model->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
		model->partTextures=keys[n][k].get();model->drawMode=0;
	}
	TextureRefs refs;refs.keys.reserve(records.size());
	DWORD extras[5]{},key100[10]{},key101[10]{};
	UINT count=0;
	for(auto &r:records)if(r.kind==StageExtraKind::Texture){
		DWORD key=0;if(!refs.acquire(r.data,r.size,key))return false;
		if(r.group==20)extras[count++]=key;
		else if(r.group==21)key100[r.index]=key;
		else key101[r.index]=key;
	}
	for(unsigned n=0;n<10;++n)for(unsigned k=0;k<5;++k){
		stage->backdropPartTextures[n][k]=keys[n][k].release();
		stage->backdropModels[n][k]=models[n][k].release();
	}
	stage->extraTextureCount=count;
	memcpy(stage->extraTextures,extras,count*sizeof(DWORD));
	memcpy(stage->key100Handles,key100,sizeof(key100));memcpy(stage->key101Handles,key101,sizeof(key101));
	refs.committed=true;return true;
}

bool WideLoadStageModelSet(StageBin * stage,UINT modelSet,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!stage||modelSet>=stage->fileBuf->modelSetStarts[2]||stage->modelSets[modelSet].list||stage->modelSets[modelSet].handle)return false;
	StageSetPlan plan;
	if(!stage_modelset_plan(data,size,stage->modelCnt,plan))return false;
	struct NewModel {
		OwnedKeys keys;
		std::unique_ptr<ModelNodes> built;
		std::unique_ptr<CModel> model;
		UINT kind=0,mode=0;
		BOOL lighting=FALSE;
	};
	std::map<UINT,NewModel> newModels;
	std::map<UINT,UINT> adds;
	for(auto &r:plan.models) {
		auto &existing=stage->models[r.model];
		auto &n=adds[r.model];++n;
		if(existing.model){
			if(existing.refs<=0 || std::uint64_t(existing.refs)+n>0x7FFFFFFF)return false;
			continue;
		}
		if(newModels.count(r.model))continue;
		auto &fresh=newModels[r.model];
		fresh.kind=r.kind;fresh.mode=r.mode;
		fresh.keys.reset(copy_player_part_keys(r.keys,r.keysSize));
		if(!fresh.keys)return false;
		fresh.built.reset(new ModelNodes(r.mesh,r.meshSize));
		if(!fresh.built||!fresh.built->nodes)return false;
	}
	std::unique_ptr<StageModelList,RawDelete> list(static_cast<StageModelList*>(operator new(4+plan.models.size()*4)));
	OwnedKeys handle(static_cast<UINT*>(operator new(4+plan.textures.size()*4)));
	if(!list||!handle)return false;
	list->count=plan.models.size();
	auto ids=reinterpret_cast<UINT*>(list.get())+1;
	for(size_t i=0;i<plan.models.size();++i)ids[i]=plan.models[i].model;
	// Modelli nuovi in ordine record (material refs identici all'ordine del gioco).
	for(auto &r:plan.models) {
		auto it=newModels.find(r.model);
		if(it==newModels.end()||it->second.model)continue;
		auto &fresh=it->second;
		auto node=fresh.built->nodes;
		if(node->textures){node->textures->ambient=0xFFFFFF;node->textures->emissive=0;}
		fresh.model.reset(new CModel);
		auto model=fresh.model.get();
		if(!model)return false;
		if(fresh.kind==3||fresh.kind==4)model->flags|=0x20;
		model->Create(g_pMGameGLInterface,g_drawFactory,node);
		model->partTextures=fresh.keys.get();
		if(fresh.kind==2||fresh.kind==4){
			model->drawMode=2;model->stage1Key=0x101;
		}else{
			model->drawMode=(node->textures && node->textures->specular!=0 && node->textures->specular!=0xFFFFFF && node->textures->specular!=0xFF0000)?2:6;
			switch(fresh.mode){
			case 2:model->stage1Key=0xFFFFFFFF;break;
			case 0:model->drawMode=2;fresh.lighting=TRUE;model->stage1Key=0x101;model->flags|=1;break;
			case 1:model->stage1Key=0x101;break;
			}
		}
	}
	TextureRefs refs;refs.keys.reserve(plan.textures.size());
	handle.get()[0]=plan.textures.size();
	for(size_t i=0;i<plan.textures.size();++i){
		DWORD key=0;
		if(!refs.acquire(plan.textures[i].data,plan.textures[i].size,key))return false;
		handle.get()[i+1]=key;
	}
	for(auto &entry:adds){
		UINT id=entry.first;
		auto &dst=stage->models[id];
		auto fresh=newModels.find(id);
		if(fresh!=newModels.end()){
			dst.kind=fresh->second.kind;dst.lighting=fresh->second.lighting;
			dst.partTextures=fresh->second.keys.release();dst.model=fresh->second.model.release();
			dst.refs=entry.second;
		}else dst.refs+=entry.second;
	}
	stage->modelSets[modelSet].list=list.release();
	stage->modelSets[modelSet].handle=reinterpret_cast<decltype(stage->modelSets[modelSet].handle)>(handle.release());
	refs.committed=true;return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
bool WideParseMapBin(MapRecord * map,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!map||map->partTextures||map->motions||map->tables||map->file)return false;
	MapPlan plan;
	if(!map_plan(data,size,true,plan))return false;
	auto &keyRecords=plan.groups[0].entries;
	auto &motionRecords=plan.groups[1].entries;
	auto &tableRecords=plan.groups[2].entries;
	// stage00 contiene le tabelle lette incondizionatamente dai menu.
	if(map->id==0 && (motionRecords.empty()||!motionRecords[0].data||
		tableRecords.size()<7||!tableRecords[0].data||!tableRecords[6].data))return false;
	std::vector<OwnedKeys> keys(keyRecords.size());
	std::vector<OwnedMotion> motions(motionRecords.size());
	std::vector<std::unique_ptr<std::uint8_t,RawDelete>> tables(tableRecords.size());
	for(size_t i=0;i<keys.size();++i)if(keyRecords[i].data){
		keys[i].reset(copy_player_part_keys(keyRecords[i].data,keyRecords[i].size));
		if(!keys[i])return false;
	}
	for(size_t i=0;i<motions.size();++i)if(motionRecords[i].data){
		motions[i].reset(WideLoadMotionCopy(motionRecords[i].data,motionRecords[i].size));
		if(!motions[i])return false;
	}
	for(size_t i=0;i<tables.size();++i)if(tableRecords[i].data){
		tables[i].reset(copy_map_table(map->id,i,tableRecords[i].data,tableRecords[i].size));
		if(!tables[i])return false;
	}
	std::unique_ptr<UINT*,RawDelete> keyTable(static_cast<UINT**>(operator new(keys.size()*sizeof(UINT*))));
	std::unique_ptr<Motion*,RawDelete> motionTable(static_cast<Motion**>(operator new(motions.size()*sizeof(Motion*))));
	std::unique_ptr<void*,RawDelete> tableTable(static_cast<void**>(operator new(tables.size()*sizeof(void*))));
	if((keys.size()&&!keyTable)||(motions.size()&&!motionTable)||(tables.size()&&!tableTable))return false;
	// I tre payload restano associati al .bin residente come nel reader originale.
	for(size_t i=0;i<keys.size();++i){
		auto p=keys[i].release();keyTable.get()[i]=p;
		if(p)WideOwn(keyRecords[i].data,p);
	}
	for(size_t i=0;i<motions.size();++i){
		auto p=motions[i].release();motionTable.get()[i]=p;
		if(p)WideOwn(motionRecords[i].data,p);
	}
	for(size_t i=0;i<tables.size();++i){
		auto p=tables[i].release();tableTable.get()[i]=p;
		if(p)WideOwn(tableRecords[i].data,p);
	}
	map->partTextures=keyTable.release(); map->partTexturesCount=keys.size();
	map->motions=motionTable.release(); map->motionCount=motions.size();
	map->tables=tableTable.release(); map->tableCount=tables.size();
	return true;
}

bool WideParseMapDat(MapRecord * map,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!map||!map->file||map->textures||map->models)return false;
	MapPlan plan;
	if(!map_plan(data,size,false,plan))return false;
	auto &textures=plan.groups[0].entries;
	auto &meshes=plan.groups[1].entries;
	TextureRefs refs;refs.keys.reserve(textures.size());
	std::vector<std::unique_ptr<ModelNodes>> built(meshes.size());
	std::vector<std::unique_ptr<CModel>> models(meshes.size());
	for(size_t i=0;i<meshes.size();++i)if(meshes[i].data){
		if(i>=map->partTexturesCount||!map->partTextures)return false;
		built[i].reset(new ModelNodes(meshes[i].data,meshes[i].size));
		if(!built[i]||!built[i]->nodes)return false;
	}
	std::unique_ptr<DWORD,RawDelete> textureTable(static_cast<DWORD*>(operator new(textures.size()*sizeof(DWORD))));
	std::unique_ptr<CModel*,RawDelete> modelTable(static_cast<CModel**>(operator new(meshes.size()*sizeof(CModel*))));
	if((textures.size()&&!textureTable)||(meshes.size()&&!modelTable))return false;
	for(size_t i=0;i<textures.size();++i){
		DWORD key=0;
		if(textures[i].data&&!refs.acquire(textures[i].data,textures[i].size,key))return false;
		textureTable.get()[i]=key;
	}
	// Stessi flags del caso 0x15 del reader originale, in particolare menu stage00.
	for(size_t i=0;i<meshes.size();++i)if(built[i]){
		models[i].reset(new CModel);
		auto model=models[i].get();if(!model)return false;
		if(map->id==0){
			switch(i-1){
			case 0:case 1:case 2:case 3:case 4:case 5:case 6:
			case 0xD:case 0xE:case 0x11:case 0x12:case 0x15:break;
			default:model->flags|=0x40;break;
			}
		}
		model->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
		model->partTextures=map->partTextures[i];
	}
	for(size_t i=0;i<models.size();++i)modelTable.get()[i]=models[i].release();
	map->textures=textureTable.release();map->textureCount=textures.size();
	map->models=modelTable.release();map->modelCount=meshes.size();
	refs.committed=true;return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
bool WideBuildProgress(ProgressFile * progress,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!progress||progress->motion||progress->models[0]||progress->models[1]||progress->models[2])return false;
	ProgressPlan plan{};
	if(!progress_plan(data,size,plan))return false;
	std::unique_ptr<ModelNodes> built[3];
	std::unique_ptr<CModel> models[3];
	OwnedMotion motion(WideLoadMotionCopy(plan.motion.data,plan.motion.size));
	if(!motion)return false;
	for(unsigned i=0;i<3;++i)if(plan.models[i].data){
		built[i].reset(new ModelNodes(plan.models[i].data,plan.models[i].size));
		if(!built[i]||!built[i]->nodes)return false;
	}
	for(unsigned i=0;i<3;++i)if(built[i]){
		models[i].reset(new CModel);
		auto m=models[i].get();if(!m)return false;
		m->flags|=0x40;
		m->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
		m->flags&=~1;m->flags&=~8;
	}
	for(unsigned i=0;i<3;++i)progress->models[i]=models[i].release();
	progress->motion=motion.release(); // originale freeProgress libera la copia
	return true;
}
namespace {
template<size_t N>
bool WideBootTextures(const void * data,size_t size,DWORD * dst,bool allowEmpty) {
	using namespace jet2::xbox360::disc;
	if(!dst)return false;
	MapSpan records[N]{};
	if(!boot_texture_plan(data,size,allowEmpty,records))return false;
	TextureRefs refs;refs.keys.reserve(N);
	DWORD keys[N]{};
	for(size_t i=0;i<N;++i){
		if(records[i].data){
			if(!refs.acquire(records[i].data,records[i].size,keys[i]))return false;
		}else keys[i]=0xFFFFFFFF;
	}
	memcpy(dst,keys,sizeof(keys));refs.committed=true;return true;
}
struct ReleaseEntryList { void operator()(CBufferEntryList * p)const{if(p)p->Release();} };
}
bool WideLoadFontTextures(const void * data,size_t size,DWORD * dst) {
	return WideBootTextures<6>(data,size,dst,false);
}
bool WideLoadLogoTextures(const void * data,size_t size,DWORD * dst) {
	return WideBootTextures<2>(data,size,dst,true);
}

bool WideParseSprNormBin(SprNormFiles * sprites,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!sprites||sprites->file||sprites->partTextures||sprites->motions)return false;
	MapPlan plan;
	if(!map_plan(data,size,true,plan,false))return false;
	auto &keyRec=plan.groups[0].entries;auto &motionRec=plan.groups[1].entries;
	std::vector<OwnedKeys> keys(keyRec.size());
	std::vector<OwnedMotion> motions(motionRec.size());
	for(size_t i=0;i<keys.size();++i)if(keyRec[i].data){
		keys[i].reset(copy_player_part_keys(keyRec[i].data,keyRec[i].size));if(!keys[i])return false;
	}
	for(size_t i=0;i<motions.size();++i)if(motionRec[i].data){
		motions[i].reset(WideLoadMotionCopy(motionRec[i].data,motionRec[i].size));if(!motions[i])return false;
	}
	std::unique_ptr<UINT*,RawDelete> kt(static_cast<UINT**>(operator new(keys.size()*sizeof(UINT*))));
	std::unique_ptr<Motion*,RawDelete> mt(static_cast<Motion**>(operator new(motions.size()*sizeof(Motion*))));
	if((keys.size()&&!kt)||(motions.size()&&!mt))return false;
	for(size_t i=0;i<keys.size();++i){
		auto p=keys[i].release();kt.get()[i]=p;if(p)WideOwn(keyRec[i].data,p);
	}
	for(size_t i=0;i<motions.size();++i){
		auto p=motions[i].release();mt.get()[i]=p;if(p)WideOwn(motionRec[i].data,p);
	}
	sprites->partTextures=kt.release();sprites->partTexturesCount=keys.size();
	sprites->motions=mt.release();sprites->motionCount=motions.size();return true;
}
bool WideParseSprNormDat(SprNormFiles * sprites,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!sprites||!sprites->file||sprites->textures||sprites->models||sprites->entryList)return false;
	MapPlan plan;
	if(!map_plan(data,size,false,plan))return false;
	auto &textures=plan.groups[0].entries;auto &meshes=plan.groups[1].entries;
	TextureRefs refs;refs.keys.reserve(textures.size());
	std::unique_ptr<CBufferEntryList,ReleaseEntryList> entry;
	std::vector<std::unique_ptr<ModelNodes>> built(meshes.size());
	std::vector<std::unique_ptr<CModel>> models(meshes.size());
	std::uint64_t total=0;
	for(size_t i=0;i<meshes.size();++i)if(meshes[i].data){
		if(i>=sprites->partTexturesCount||!sprites->partTextures||
			(sprnorm_model_texture1(i)&&(textures.size()<2||!textures[1].data)))return false;
		std::uint32_t count=0;if(!View(meshes[i].data,meshes[i].size).le32(4,count))return false;
		total+=count;if(total>262144)return false;
		built[i].reset(new ModelNodes(meshes[i].data,meshes[i].size));
		if(!built[i]||!built[i]->nodes)return false;
	}
	std::unique_ptr<DWORD,RawDelete> tt(static_cast<DWORD*>(operator new(textures.size()*sizeof(DWORD))));
	std::unique_ptr<CModel*,RawDelete> mt(static_cast<CModel**>(operator new(meshes.size()*sizeof(CModel*))));
	if((textures.size()&&!tt)||(meshes.size()&&!mt))return false;
	for(size_t i=0;i<textures.size();++i){
		DWORD key=0;if(textures[i].data&&!refs.acquire(textures[i].data,textures[i].size,key))return false;
		tt.get()[i]=key;
	}
	CBufferEntryList * list=NULL;
	if(g_drawFactory->CreateEntryList(static_cast<UINT>(total),0,&list)<0||!list){if(list)list->Release();return false;}
	entry.reset(list);
	// Mantiene shared list e le quattro liste di indici del parser originale.
	for(size_t i=0;i<meshes.size();++i)if(built[i]){
		models[i].reset(new CModel);auto m=models[i].get();if(!m)return false;
		if(sprnorm_model_flat(i))m->flags|=0x40;
		if(sprnorm_model_skin(i)){m->flags|=2;m->shaderIndex=3;}
		m->CreateShared(g_pMGameGLInterface,list,built[i]->nodes);
		m->partTextures=sprites->partTextures[i];
		if(sprnorm_model_texture1(i)){m->stage1Key=tt.get()[1];m->drawMode=2;}
		if(sprnorm_model_mode5(i))m->drawMode=5;
		m->flags&=~8;m->flags&=~1;
	}
	for(size_t i=0;i<models.size();++i)mt.get()[i]=models[i].release();
	sprites->textures=tt.release();sprites->textureCount=textures.size();
	sprites->models=mt.release();sprites->modelCount=meshes.size();
	sprites->entryList=reinterpret_cast<decltype(sprites->entryList)>(entry.release());
	refs.committed=true;return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
bool WideRelocateCacheTable(void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	static_assert(sizeof(SCacheTable)==8 && sizeof(char*)==4,"cache table native PPC32");
	if(!data || reinterpret_cast<std::uintptr_t>(data)%4)return false;
	CachePathPlan plan;
	if(!cache_path_plan(data,size,plan))return false;
	auto base=static_cast<char*>(data);
	auto table=static_cast<SCacheTable*>(data);
	// I puntatori hanno 4 byte su Xenon; le stringhe non cambiano.
	table->count=plan.paths.size();
	table->paths=plan.paths.empty()?NULL:reinterpret_cast<char**>(base+plan.array);
	for(size_t i=0;i<plan.paths.size();++i)table->paths[i]=base+plan.paths[i];
	return true;
}

bool WideParseTitleBin(TitleFile * title,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!title||title->partTextures||title->motions)return false;
	MapPlan plan;
	if(!map_plan(data,size,true,plan,false)||plan.groups[1].entries.empty()||!plan.groups[1].entries[0].data)return false;
	for(size_t i=0;i<title->modelCount;++i)
		if(title->models[i]&&i>=plan.groups[0].entries.size())return false;
	SprNormFiles proxy{};
	if(!WideParseSprNormBin(&proxy,data,size))return false;
	title->partTextures=proxy.partTextures;title->partTexturesCount=proxy.partTexturesCount;
	title->motions=proxy.motions;title->motionCount=proxy.motionCount;
	return true;
}
bool WideParseTitleDat(TitleFile * title,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!title||title->models||title->textures)return false;
	MapPlan plan;
	if(!map_plan(data,size,false,plan))return false;
	auto &textures=plan.groups[0].entries;auto &meshes=plan.groups[1].entries;
	if(meshes.size()<7)return false;
	for(size_t i=0;i<7;++i)if(!meshes[i].data)return false; // CTitleScreen usa i 7 senza null check
	TextureRefs refs;refs.keys.reserve(textures.size());
	std::vector<std::unique_ptr<ModelNodes>> built(meshes.size());
	std::vector<std::unique_ptr<CModel>> models(meshes.size());
	for(size_t i=0;i<meshes.size();++i)if(meshes[i].data){
		built[i].reset(new ModelNodes(meshes[i].data,meshes[i].size));
		if(!built[i]||!built[i]->nodes)return false;
	}
	std::unique_ptr<DWORD,RawDelete> tt(static_cast<DWORD*>(operator new(textures.size()*sizeof(DWORD))));
	std::unique_ptr<CModel*,RawDelete> mt(static_cast<CModel**>(operator new(meshes.size()*sizeof(CModel*))));
	if((textures.size()&&!tt)||(meshes.size()&&!mt))return false;
	for(size_t i=0;i<textures.size();++i){
		DWORD key=0xFFFFFFFF;
		if(textures[i].data&&!refs.acquire(textures[i].data,textures[i].size,key))return false;
		tt.get()[i]=key;
	}
	for(size_t i=0;i<meshes.size();++i)if(built[i]){
		models[i].reset(new CModel);auto m=models[i].get();if(!m)return false;
		m->flags|=0x40;m->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
		m->flags&=~1;m->flags&=~8;
	}
	for(size_t i=0;i<models.size();++i)mt.get()[i]=models[i].release();
	title->textures=tt.release();title->textureCount=textures.size();
	title->models=mt.release();title->modelCount=meshes.size();
	refs.committed=true;return true;
}

bool WideLoadDemoSized(LoadedDemo * demo,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!demo)return false;
	DemoPlan plan;
	if(!demo_plan(data,size,plan))return false;
	View v(data,size);auto raw=static_cast<const std::uint8_t*>(data);
	struct Owned { const void* origin;std::unique_ptr<void,RawDelete> data; };
	std::vector<Owned> owned;
	std::unique_ptr<DemoEntry,RawDelete> entries(static_cast<DemoEntry*>(operator new(plan.entries.size()*sizeof(DemoEntry))));
	if(!entries)return false;
	std::memset(entries.get(),0,plan.entries.size()*sizeof(DemoEntry));
	for(size_t i=0;i<plan.entries.size();++i){
		auto &e=plan.entries[i];auto &dst=entries.get()[i];dst.frames=e.frames;
		for(unsigned j=0;j<4;++j)if(e.players[j]){
			auto span=demo_span(plan.players,e.players[j]);if(!span)return false;
			std::unique_ptr<void,RawDelete> store(operator new(sizeof(PlayerStart)+span->size-52));
			if(!store)return false;
			auto player=static_cast<PlayerStart*>(store.get());
			std::memset(player,0,sizeof(PlayerStart));
			auto off=span->offset;
			v.integer(off,Order::Little,player->state);v.integer(off+4,Order::Little,player->startFlags);
			v.f32(off+8,player->startSpeed);v.f32(off+12,player->startPosition.x);v.f32(off+16,player->startPosition.y);v.f32(off+20,player->startPosition.z);
			for(unsigned k=0;k<3;++k)v.integer(off+24+k*4,Order::Little,player->startAngles[k]);
			v.integer(off+36,Order::Little,player->movementState);v.integer(off+40,Order::Little,player->recordOffset);
			if(span->size>52){
				player->inputRecord=reinterpret_cast<DWORD*>(player+1);
				if(!demo_input_to_native(raw+off+52,span->size-52,player->inputRecord))return false;
			}
			dst.players[j]=player;owned.push_back({raw+off,std::move(store)});
		}
		dst.cameraCount=e.cameraCount;
		std::unique_ptr<void,RawDelete> camStore(operator new(e.cameraCount*sizeof(DemoCamEntry)));
		if(!camStore)return false;
		auto cameras=static_cast<DemoCamEntry*>(camStore.get());
		std::memset(cameras,0,e.cameraCount*sizeof(DemoCamEntry));
		for(size_t j=0;j<e.cameraCount;++j){
			auto at=std::size_t(e.cameras)+j*48;auto &c=cameras[j];
			std::uint32_t key=0;
			v.integer(at,Order::Little,c.frames);v.integer(at+4,Order::Little,c.flags);v.integer(at+8,Order::Little,c.mode);v.le32(at+12,key);
			v.f32(at+16,c.pose.eye.x);v.f32(at+20,c.pose.eye.y);v.f32(at+24,c.pose.eye.z);
			v.f32(at+28,c.pose.target.x);v.f32(at+32,c.pose.target.y);v.f32(at+36,c.pose.target.z);
			v.integer(at+40,Order::Little,c.pose.fov);v.integer(at+44,Order::Little,c.pose.roll);
			if(key){
				auto span=demo_span(plan.keys,key);if(!span)return false;
				std::unique_ptr<void,RawDelete> motion(build_camera_copy<CameraAnim,CameraPath,CameraKeyVector,CameraKeyValue>(raw+key,span->size));
				if(!motion)return false;
				c.keys=static_cast<CameraAnim*>(motion.get());
				owned.push_back({raw+key,std::move(motion)});
			}
		}
		dst.cameras=cameras;owned.push_back({raw+e.cameras,std::move(camStore)});
	}
	for(auto &a:owned)WideOwn(a.origin,a.data.release());
	demo->count=plan.entries.size();demo->missionCode=plan.mission;
	for(unsigned i=0;i<4;++i)demo->charIds[i]=plan.chars[i];
	demo->entries=entries.release();WideOwn(data,demo->entries);
	return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
bool WideParseGarageBin(GarageRecord * map,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!map||map->partTextures||map->animations||map->tables||map->file)return false;
	MapPlan plan;
	if(!garage_plan(data,size,true,plan))return false;
	auto &keyRecords=plan.groups[0].entries;
	auto &motionRecords=plan.groups[1].entries;
	auto &tableRecords=plan.groups[2].entries;
	if(!garage_tables_valid(map->id,tableRecords))return false;
	std::vector<OwnedKeys> keys(keyRecords.size());
	std::vector<OwnedMotion> motions(motionRecords.size());
	std::vector<std::unique_ptr<std::uint8_t,RawDelete>> tables(tableRecords.size());
	for(size_t i=0;i<keys.size();++i)if(keyRecords[i].data){
		keys[i].reset(copy_player_part_keys(keyRecords[i].data,keyRecords[i].size));
		if(!keys[i])return false;
	}
	for(size_t i=0;i<motions.size();++i)if(motionRecords[i].data){
		motions[i].reset(WideLoadMotionCopy(motionRecords[i].data,motionRecords[i].size));
		if(!motions[i])return false;
	}
	for(size_t i=0;i<tables.size();++i)if(tableRecords[i].data){
		tables[i].reset(copy_garage_table(map->id,i,tableRecords[i].data,tableRecords[i].size));
		if(!tables[i])return false;
	}
	std::unique_ptr<UINT*,RawDelete> keyTable(static_cast<UINT**>(operator new(keys.size()*sizeof(UINT*))));
	std::unique_ptr<Motion*,RawDelete> motionTable(static_cast<Motion**>(operator new(motions.size()*sizeof(Motion*))));
	std::unique_ptr<void*,RawDelete> tableTable(static_cast<void**>(operator new(tables.size()*sizeof(void*))));
	if((keys.size()&&!keyTable)||(motions.size()&&!motionTable)||(tables.size()&&!tableTable))return false;
	// I tre payload restano associati al .bin residente come nel reader originale.
	for(size_t i=0;i<keys.size();++i){
		auto p=keys[i].release();keyTable.get()[i]=p;
		if(p)WideOwn(keyRecords[i].data,p);
	}
	for(size_t i=0;i<motions.size();++i){
		auto p=motions[i].release();motionTable.get()[i]=p;
		if(p)WideOwn(motionRecords[i].data,p);
	}
	for(size_t i=0;i<tables.size();++i){
		auto p=tables[i].release();tableTable.get()[i]=p;
		if(p)WideOwn(tableRecords[i].data,p);
	}
	map->partTextures=keyTable.release(); map->partTexturesCount=keys.size();
	map->animations=motionTable.release(); map->animationCount=motions.size();
	map->tables=tableTable.release(); map->tableCount=tables.size();
	return true;
}

bool WideParseGarageDat(GarageRecord * map,const void * data,size_t size) {
	using namespace jet2::xbox360::disc;
	if(!map||!map->file||map->textures1||map->textures2||map->models)return false;
	MapPlan plan;
	if(!garage_plan(data,size,false,plan))return false;
	auto &textures=plan.groups[0].entries;
	auto &textures2=plan.groups[1].entries;
	auto &meshes=plan.groups[2].entries;
	if(map->id>1 || (map->id==0 && meshes.size()>0xD && meshes[0xD].data && (textures2.empty()||!textures2[0].data)))return false;
	TextureRefs refs;refs.keys.reserve(textures.size()+textures2.size());
	std::vector<std::unique_ptr<ModelNodes>> built(meshes.size());
	std::vector<std::unique_ptr<CModel>> models(meshes.size());
	for(size_t i=0;i<meshes.size();++i)if(meshes[i].data){
		if(i>=map->partTexturesCount||!map->partTextures)return false;
		built[i].reset(new ModelNodes(meshes[i].data,meshes[i].size));
		if(!built[i]||!built[i]->nodes)return false;
	}
	std::unique_ptr<DWORD,RawDelete> textureTable(static_cast<DWORD*>(operator new(textures.size()*sizeof(DWORD))));
	std::unique_ptr<DWORD,RawDelete> textureTable2(static_cast<DWORD*>(operator new(textures2.size()*sizeof(DWORD))));
	std::unique_ptr<CModel*,RawDelete> modelTable(static_cast<CModel**>(operator new(meshes.size()*sizeof(CModel*))));
	if((textures.size()&&!textureTable)||(textures2.size()&&!textureTable2)||(meshes.size()&&!modelTable))return false;
	for(size_t i=0;i<textures.size();++i){
		DWORD key=0;
		if(textures[i].data&&!refs.acquire(textures[i].data,textures[i].size,key))return false;
		textureTable.get()[i]=key;
	}
	for(size_t i=0;i<textures2.size();++i){DWORD key=0;
		if(textures2[i].data&&!refs.acquire(textures2[i].data,textures2[i].size,key))return false;
		textureTable2.get()[i]=key;
	}
	// Stessi flags e draw mode del reader Garage originale.
	for(size_t i=0;i<meshes.size();++i)if(built[i]){
		models[i].reset(new CModel);
		auto model=models[i].get();if(!model)return false;
		if(garage_flat_model(map->id,i))model->flags|=0x40;
		model->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
		model->partTextures=map->partTextures[i];
		if(map->id==0&&i==0xD){model->stage1Key=textureTable2.get()[0];model->drawMode=2;}
		model->flags&=~1;model->flags&=~8;
	}
	for(size_t i=0;i<models.size();++i)modelTable.get()[i]=models[i].release();
	map->textures1=textureTable.release();map->textures1Count=textures.size();
	map->textures2=textureTable2.release();map->textures2Count=textures2.size();
	map->models=modelTable.release();map->modelCount=meshes.size();
	refs.committed=true;return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
bool WideBuildCharIcon(CharIconRecord* icon,const void* bytes,size_t size){
    using namespace jet2::xbox360::disc;
    if(!icon)return false;
    for(unsigned i=0;i<2;++i)if(icon->textureKeys[i])return false;
    for(unsigned i=0;i<3;++i)if(icon->partTextures[i]||icon->models[i])return false;
    IconPlan p{};if(!icon_plan(bytes,size,p))return false;
    OwnedKeys keys[3];std::unique_ptr<ModelNodes> built[3];std::unique_ptr<CModel> models[3];
    for(unsigned i=0;i<3;++i){
        if(p.keys[i].data){keys[i].reset(copy_player_part_keys(p.keys[i].data,p.keys[i].size));if(!keys[i])return false;}
        if(p.models[i].data){built[i].reset(new ModelNodes(p.models[i].data,p.models[i].size));if(!built[i]||!built[i]->nodes)return false;}
    }
    TextureRefs refs;refs.keys.reserve(2);DWORD textureKeys[2]{};
    for(unsigned i=0;i<2;++i)if(p.textures[i].data&&!refs.acquire(p.textures[i].data,p.textures[i].size,textureKeys[i]))return false;
    for(unsigned i=0;i<3;++i)if(built[i]){
        models[i].reset(new CModel);if(!models[i])return false;
        models[i]->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
        models[i]->partTextures=keys[i].get();models[i]->flags&=~1;
    }
    // IconRecord possiede direttamente le copie, perché .dat viene liberato.
    for(unsigned i=0;i<3;++i){icon->partTextures[i]=keys[i].release();icon->models[i]=models[i].release();}
    memcpy(icon->textureKeys,textureKeys,sizeof(textureKeys));refs.committed=true;return true;
}
bool WideLoadEndingTextures(const void* data,size_t size,DWORD* dst){
    using namespace jet2::xbox360::disc;
    if(!dst)return false;
    MapSpan spans[5]{};if(!ending_texture_plan(data,size,spans))return false;
    TextureRefs refs;refs.keys.reserve(5);DWORD keys[5]{};
    for(unsigned i=0;i<5;++i)if(spans[i].data&&!refs.acquire(spans[i].data,spans[i].size,keys[i]))return false;
    memcpy(dst,keys,sizeof(keys));refs.committed=true;return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
bool WideBuildMissionDat(LoadedMissionDat* dat,const void* bytes,size_t size){
    using namespace jet2::xbox360::disc;
    if(!dat||dat->recordHeads||dat->drawRecords)return false;
    std::vector<MissionTagRecord> plan;
    if(!mission_dat_plan(bytes,size,dat->count,plan))return false;
    std::vector<std::unique_ptr<ModelNodes>> built(plan.size());
    std::vector<std::unique_ptr<MissionDatRecordHead>> heads(dat->count);
    std::vector<std::unique_ptr<BatchDrawRecord>> draws(dat->count);
    size_t vertices=0,indices=0;
    for(size_t i=0;i<plan.size();++i){
        auto &r=plan[i];built[i].reset(new ModelNodes(r.mesh.data,r.mesh.size));
        auto node=built[i]?built[i]->nodes:nullptr;
        if(!node||!node->model)return false;
        auto m=node->model;
        // AppendMesh copia blocchi 32 byte e WORD nativi. Nessuna conversione duplicata.
        if(m->flags!=0x1206||m->stride!=32||m->primitiveKind!=0||m->indexCount%3||
           m->vertexCount>=0x10000-vertices||m->indexCount>=0x40000-indices)return false;
        vertices+=m->vertexCount;indices+=m->indexCount;
        heads[r.index].reset(new MissionDatRecordHead);
        draws[r.index].reset(new BatchDrawRecord);
        if(!heads[r.index]||!draws[r.index])return false;
        auto h=heads[r.index].get();h->index=r.index;h->size=r.size;h->type=r.type;h->unused_0x0C=r.unused;
        memcpy(h->matrix,r.matrix,sizeof(r.matrix));
        draws[r.index]->texture=NULL;
    }
    std::unique_ptr<MissionDatRecordHead*,RawDelete> table(static_cast<MissionDatRecordHead**>(operator new(dat->count*sizeof(MissionDatRecordHead*))));
    std::unique_ptr<BatchDrawRecord*,RawDelete> drawTable(static_cast<BatchDrawRecord**>(operator new(dat->count*sizeof(BatchDrawRecord*))));
    if(dat->count&&(!table||!drawTable))return false;
    if(g_batchBuffer.com||g_batchBuffer.handle||g_batchBuffer.mesh.vertices||g_batchBuffer.mesh.indices)return false;
    auto clearCpu=[](){
        operator delete(g_batchBuffer.mesh.vertices);operator delete(g_batchBuffer.mesh.indices);
        memset(&g_batchBuffer.mesh,0,sizeof(g_batchBuffer.mesh));
    };
    if(g_batchBuffer.AllocBuffers()<0){clearCpu();return false;}
    for(size_t i=0;i<plan.size();++i)if(g_batchBuffer.AppendMesh(draws[plan[i].index].get(),built[i]->nodes->model)<0){clearCpu();return false;}
    // Non chiamare CreateMeshHandle originale se CreateEntryList fallisce.
    if(g_drawFactory->CreateEntryList(1,0,&g_batchBuffer.com)<0||!g_batchBuffer.com){
        g_batchBuffer.ReleaseMesh();clearCpu();return false;
    }
    g_batchBuffer.handle=g_batchBuffer.com->MakeEntryFromMesh(0x1206,&g_batchBuffer.mesh,0x100);
    clearCpu();
    if(!g_batchBuffer.handle){g_batchBuffer.ReleaseMesh();return false;}
    for(size_t i=0;i<dat->count;++i){table.get()[i]=heads[i].release();drawTable.get()[i]=draws[i].release();}
    dat->recordHeads=table.release();dat->drawRecords=drawTable.release();return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
bool WideBuildPeopleBin(PeopleFile* rec,const void* data,size_t size){
    using namespace jet2::xbox360::disc;
    if(!rec||rec->partTextures||rec->variantAnimations||rec->sharedAnimations)return false;
    MapPlan p;if(!map_plan(data,size,true,p,true,false,true))return false;
    auto& kr=p.groups[0].entries;auto& vr=p.groups[1].entries;auto& sr=p.groups[2].entries;
    std::vector<OwnedKeys> keys(kr.size());std::vector<OwnedMotion> variants(vr.size()),shared(sr.size());
    for(size_t i=0;i<keys.size();++i)if(kr[i].data){keys[i].reset(copy_player_part_keys(kr[i].data,kr[i].size));if(!keys[i])return false;}
    for(size_t i=0;i<variants.size();++i)if(vr[i].data){variants[i].reset(WideLoadMotionCopy(vr[i].data,vr[i].size));if(!variants[i])return false;}
    for(size_t i=0;i<shared.size();++i)if(sr[i].data){shared[i].reset(WideLoadMotionCopy(sr[i].data,sr[i].size));if(!shared[i])return false;}
    std::unique_ptr<UINT*,RawDelete> kt(static_cast<UINT**>(operator new(keys.size()*sizeof(UINT*))));
    std::unique_ptr<Motion*,RawDelete> vt(static_cast<Motion**>(operator new(variants.size()*sizeof(Motion*))));
    std::unique_ptr<Motion*,RawDelete> st(static_cast<Motion**>(operator new(shared.size()*sizeof(Motion*))));
    if((keys.size()&&!kt)||(variants.size()&&!vt)||(shared.size()&&!st))return false;
    for(size_t i=0;i<keys.size();++i){auto ptr=keys[i].release();kt.get()[i]=ptr;if(ptr)WideOwn(kr[i].data,ptr);}
    for(size_t i=0;i<variants.size();++i){auto ptr=variants[i].release();vt.get()[i]=ptr;if(ptr)WideOwn(vr[i].data,ptr);}
    for(size_t i=0;i<shared.size();++i){auto ptr=shared[i].release();st.get()[i]=ptr;if(ptr)WideOwn(sr[i].data,ptr);}
    rec->partTextures=kt.release();rec->partTexturesCount=keys.size();
    rec->variantAnimations=vt.release();rec->variantAnimationCount=variants.size();
    rec->sharedAnimations=st.release();rec->sharedAnimationCount=shared.size();
    return true;
}
bool WideBuildPeopleDat(PeopleFile* rec,const void* data,size_t size){
    using namespace jet2::xbox360::disc;
    if(!rec||rec->textureKeys||rec->models)return false;
    MapPlan p;if(!map_plan(data,size,false,p))return false;
    auto& textures=p.groups[0].entries;auto& meshes=p.groups[1].entries;
    std::vector<std::unique_ptr<ModelNodes>> built(meshes.size());
    std::vector<std::unique_ptr<CModel>> models(meshes.size());
    for(size_t i=0;i<meshes.size();++i)if(meshes[i].data){
        built[i].reset(new ModelNodes(meshes[i].data,meshes[i].size));if(!built[i]||!built[i]->nodes)return false;
    }
    std::unique_ptr<DWORD,RawDelete> tt(static_cast<DWORD*>(operator new(textures.size()*sizeof(DWORD))));
    std::unique_ptr<CModel*,RawDelete> mt(static_cast<CModel**>(operator new(meshes.size()*sizeof(CModel*))));
    if((textures.size()&&!tt)||(meshes.size()&&!mt))return false;
    TextureRefs refs;refs.keys.reserve(textures.size());
    for(size_t i=0;i<textures.size();++i){
        DWORD key=0xFFFFFFFF;if(textures[i].data&&!refs.acquire(textures[i].data,textures[i].size,key))return false;tt.get()[i]=key;
    }
    for(size_t i=0;i<meshes.size();++i)if(built[i]){
        models[i].reset(new CModel);auto m=models[i].get();if(!m)return false;
        m->flags&=~8;
        if(i!=0x27){
            m->flags|=2;m->shaderIndex=2;m->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
            m->stage1Key=TextureKeyForKind(0);m->stage1Transform.x=m->stage1Transform.y=0.25f;
            m->stage1Transform.z=m->stage1Transform.w=0.0f;
        }else{m->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);m->flags&=~1;}
    }
    for(size_t i=0;i<models.size();++i)mt.get()[i]=models[i].release();
    rec->models=mt.release();rec->modelCount=models.size();rec->textureKeys=tt.release();rec->textureCount=textures.size();refs.committed=true;return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
CollisionTreeNode* WideCopyCollisionTree(const void* data,size_t size){
    using namespace jet2::xbox360::disc;
    static_assert(sizeof(CollisionTreeNode)==0x30&&sizeof(CollisionTreeSource)==0x10&&sizeof(void*)==4);
    CollisionTreePlan p;if(!collision_tree_plan(data,size,p))return nullptr;
    auto copy=static_cast<BYTE*>(operator new(size));if(!copy)return nullptr;
    if(!normalize_collision_tree(data,size,p,copy)){operator delete(copy);return nullptr;}
    for(auto at:p.pointers){
        UINT off=0;memcpy(&off,copy+at,4);void* ptr=copy+off;
        memcpy(copy+at,&ptr,4);
    }
    return reinterpret_cast<CollisionTreeNode*>(copy);
}
namespace {
struct ObjectDatBuild {
    jet2::xbox360::disc::MapPlan plan;
    TextureRefs refs;
    std::unique_ptr<DWORD,RawDelete> textures[2];
    std::unique_ptr<CModel*,RawDelete> modelTables[2];
    std::vector<std::unique_ptr<ModelNodes>> built[2];
    std::vector<std::unique_ptr<CModel>> models[2];
    bool prepare(const void* data,size_t size,bool car){
        using namespace jet2::xbox360::disc;
        if(!object_dat_plan(data,size,car,plan))return false;
        refs.keys.reserve(plan.groups[0].entries.size()+plan.groups[1].entries.size());
        for(unsigned j=0;j<(car?2u:1u);++j){
            auto& m=plan.groups[j+2].entries;built[j].resize(m.size());models[j].resize(m.size());
            modelTables[j].reset(static_cast<CModel**>(operator new(m.size()*sizeof(CModel*))));
            if(m.size()&&!modelTables[j])return false;
            for(size_t i=0;i<m.size();++i){
                modelTables[j].get()[i]=nullptr;
                if(m[i].data){
                    built[j][i].reset(new ModelNodes(m[i].data,m[i].size));
                    if(!built[j][i]||!built[j][i]->nodes)return false;
                    models[j][i].reset(new CModel);if(!models[j][i])return false;
                    modelTables[j].get()[i]=models[j][i].get();
                }
            }
        }
        for(unsigned j=0;j<2;++j){
            auto& t=plan.groups[j].entries;
            textures[j].reset(static_cast<DWORD*>(operator new(t.size()*sizeof(DWORD))));
            if(t.size()&&!textures[j])return false;
            for(size_t i=0;i<t.size();++i){
                DWORD key=0;if(t[i].data&&!refs.acquire(t[i].data,t[i].size,key))return false;
                textures[j].get()[i]=key;
            }
        }
        return true;
    }
    CModel** releaseModels(unsigned j){
        for(size_t i=0;i<models[j].size();++i)modelTables[j].get()[i]=models[j][i].release();
        return modelTables[j].release();
    }
};
}
void SetupStageObjectModel(StageObjFile* file,UINT index,ModelNode* nodes);
bool WideStageObjectTextureRefsValid(UINT fileNumber,UINT index,UINT textureCount);
bool WideBuildStageObjDat(StageObjFile* file,const void* bytes,size_t size){
    using namespace jet2::xbox360::disc;
    if(!file||!file->bin||file->textures1||file->textures2||file->models||file->device)return false;
    ObjectDatBuild b;if(!b.prepare(bytes,size,false))return false;
    size_t entries=0;
    for(size_t i=0;i<b.built[0].size();++i)if(b.built[0][i]){
        if(!file->partTextures||i>=file->partTexturesCount||!WideStageObjectTextureRefsValid(file->fileNumber,i,b.plan.groups[0].entries.size()))return false;
        UINT count=0;View(b.plan.groups[2].entries[i].data,b.plan.groups[2].entries[i].size).le32(4,count);
        if(count>65536-entries)return false;entries+=count;
    }
    CBufferEntryList* list=nullptr;
    HRESULT hr=g_drawFactory->CreateEntryList(entries,0,&list);
    std::unique_ptr<CBufferEntryList,ReleaseEntryList> owner(list);
    if(hr<0||!list)return false;
    StageObjFile temp=*file;temp.device=list;
    temp.models=b.modelTables[0].get();temp.textures1=b.textures[0].get();temp.textures2=b.textures[1].get();
    temp.textures1Count=b.plan.groups[0].entries.size();temp.textures2Count=b.plan.groups[1].entries.size();
    for(size_t i=0;i<b.built[0].size();++i)if(b.built[0][i]){
        SetupStageObjectModel(&temp,i,b.built[0][i]->nodes);temp.models[i]->partTextures=file->partTextures[i];
    }
    file->device=owner.release();file->models=b.releaseModels(0);file->modelCount=b.built[0].size();
    file->textures1=b.textures[0].release();file->textures1Count=temp.textures1Count;
    file->textures2=b.textures[1].release();file->textures2Count=temp.textures2Count;
    b.refs.committed=true;return true;
}
bool WideBuildCarDat(CarObject* file,const void* bytes,size_t size){
    if(!file||!file->dat||file->textures1||file->textures2||file->models1||file->models2)return false;
    ObjectDatBuild b;if(!b.prepare(bytes,size,true))return false;
    for(unsigned j=0;j<2;++j)for(size_t i=0;i<b.built[j].size();++i)if(b.built[j][i]){
        auto parts=j?file->partTextures2:file->partTextures1;
        auto count=j?file->partTextures2Count:file->partTextures1Count;
        if(!parts||i>=count||(!j&&b.plan.groups[0].entries.empty()))return false;
        auto m=b.models[j][i].get();
        if(!j){m->flags|=2;m->shaderIndex=2;}
        m->Create(g_pMGameGLInterface,g_drawFactory,b.built[j][i]->nodes);
        if(!j)m->stage1Key=b.textures[0].get()[0];
        m->drawMode=2;m->partTextures=parts[i];
    }
    file->models1=b.releaseModels(0);file->models1Count=b.built[0].size();
    file->models2=b.releaseModels(1);file->models2Count=b.built[1].size();
    file->textures1=b.textures[0].release();file->textures1Count=b.plan.groups[0].entries.size();
    file->textures2=b.textures[1].release();file->textures2Count=b.plan.groups[1].entries.size();
    b.refs.committed=true;return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
namespace {
using namespace jet2::xbox360::disc;
using RawBlock=std::unique_ptr<std::uint8_t,RawDelete>;
static void normalizeWords(const View& v,BYTE* dst,size_t off,size_t bytes){
    for(size_t j=0;j<bytes;j+=4){UINT x=0;v.le32(off+j,x);memcpy(dst+off+j,&x,4);}
}
static RawBlock copyRail(MapSpan rec){
    std::uint32_t off=0,count=0;
    if(!object_rail_plan(rec.data,rec.size,off,count))return {};
    RawBlock dst(static_cast<BYTE*>(operator new(rec.size)));if(!dst)return {};
    memcpy(dst.get(),rec.data,rec.size);View v(rec.data,rec.size);
    normalizeWords(v,dst.get(),0,12);
    if(off){normalizeWords(v,dst.get(),off,count*24u);void* ptr=dst.get()+off;memcpy(dst.get(),&ptr,4);}
    return dst;
}
static RawBlock copyTag(MapSpan rec){
    ObjectTagPlan p{};
    if(!object_tag_plan(rec.data,rec.size,p))return {};
    RawBlock dst(static_cast<BYTE*>(operator new(rec.size)));if(!dst)return {};
    memcpy(dst.get(),rec.data,rec.size);View v(rec.data,rec.size);
    normalizeWords(v,dst.get(),0,0xB8);
    if(p.marks)normalizeWords(v,dst.get(),p.marks,p.count*0xA8u);
    if(p.points)normalizeWords(v,dst.get(),p.points,0x48); // ultimi 8 byte sono padding
    if(p.volume)normalizeWords(v,dst.get(),p.volume,0x90);
    if(p.matrix)normalizeWords(v,dst.get(),p.matrix,0x40);
    RelocateTagRecord(reinterpret_cast<TagData*>(dst.get()));return dst;
}
struct BinTable {
    std::vector<RawBlock> blocks;
    std::unique_ptr<void*,RawDelete> table;
    bool build(const MapGroup& g){
        blocks.resize(g.entries.size());
        table.reset(static_cast<void**>(operator new(g.entries.size()*sizeof(void*))));
        return !g.entries.size()||table!=nullptr;
    }
    void** publish(const MapGroup& g){
        for(size_t i=0;i<blocks.size();++i){
            auto ptr=blocks[i].release();table.get()[i]=ptr;
            if(ptr)WideOwn(g.entries[i].data,ptr);
        }
        return table.release();
    }
};
}
bool WideBuildStageObjBin(StageObjFile* file,const void* bytes,size_t size){
    if(!file||file->fileNumber>4||file->bin||file->partTextures||file->motions||file->collisionTrees||file->recordTables||file->pathsAndChildren||file->boxParts)return false;
    MapPlan p;if(!object_bin_plan(bytes,size,false,p))return false;
    BinTable tables[6];
    for(unsigned group=0;group<6;++group)if(!tables[group].build(p.groups[group]))return false;
    // Riferimenti a ChildEntry conosciuti dalla ParentRecord: validare tipo e numero prima del cast.
    std::map<size_t,size_t> childCounts;
    if(p.groups[3].entries.size()>0xC){
        auto r=p.groups[3].entries[0xC];
        if(r.data){
            if(r.size%0x40)return false;
            View v(r.data,r.size);
            for(size_t off=0;off<r.size;off+=0x40){
                UINT key=0,count=0;v.le32(off+8,key);v.le32(off+12,count);
                if(!count)continue;
                UINT base=file->fileNumber<<10;
                if(key<base||key-base>=p.groups[4].entries.size()||object_rail_slot(file->fileNumber,key-base))return false;
                auto& n=childCounts[key-base];if(count>n)n=count;
            }
        }
    }
    for(unsigned group=0;group<6;++group){
        auto& entries=p.groups[group].entries;
        for(size_t i=0;i<entries.size();++i){
            auto r=entries[i];if(!r.data)continue;
            RawBlock fresh;
            switch(group){
            case 0:fresh.reset(reinterpret_cast<BYTE*>(copy_player_part_keys(r.data,r.size)));break;
            case 1:fresh.reset(reinterpret_cast<BYTE*>(WideLoadMotionCopy(r.data,r.size)));break;
            case 2:fresh.reset(reinterpret_cast<BYTE*>(WideCopyCollisionTree(r.data,r.size)));break;
            case 3:{
                auto stride=stage_record_stride(i);
                // Slot 3/0xA non hanno consumer tipizzato: bytes originali restano nel .bin; non esporre come struct.
                if(!stride)continue;
                fresh.reset(copy_object_records(r.data,r.size,stride,i==0?0x30:stride));break;
            }
            case 4:
                if(object_rail_slot(file->fileNumber,i))fresh=copyRail(r);
                else {
                    auto f=childCounts.find(i);if(f==childCounts.end())continue;
                    if(r.size/0x20<f->second)return false;
                    fresh.reset(copy_object_records(r.data,r.size,0x20,0x20));
                }
                break;
            case 5:fresh.reset(copy_object_records(r.data,r.size,0x74,0x74));break;
            }
            if(!fresh)return false;
            tables[group].blocks[i]=std::move(fresh);
        }
    }
    for(auto c:childCounts)if(!tables[4].blocks[c.first])return false;
    file->partTextures=reinterpret_cast<UINT**>(tables[0].publish(p.groups[0]));file->partTexturesCount=p.groups[0].entries.size();
    file->motions=reinterpret_cast<Motion**>(tables[1].publish(p.groups[1]));file->motionCount=p.groups[1].entries.size();
    file->collisionTrees=tables[2].publish(p.groups[2]);file->collisionTreeCount=p.groups[2].entries.size();
    file->recordTables=tables[3].publish(p.groups[3]);file->recordTableCount=p.groups[3].entries.size();
    file->pathsAndChildren=tables[4].publish(p.groups[4]);file->pathsAndChildrenCount=p.groups[4].entries.size();
    file->boxParts=tables[5].publish(p.groups[5]);file->boxPartCount=p.groups[5].entries.size();
    return true;
}
bool WideBuildCarBin(CarObject* file,const void* bytes,size_t size){
    if(!file||file->dat||file->tracks||file->partTextures1||file->partTextures2||file->colliders||file->tags||file->recordTables||file->boxParts)return false;
    MapPlan p;if(!object_bin_plan(bytes,size,true,p))return false;
    BinTable tables[7];
    for(unsigned group=0;group<7;++group){
        if(!tables[group].build(p.groups[group]))return false;
        auto& entries=p.groups[group].entries;
        for(size_t i=0;i<entries.size();++i){
            auto r=entries[i];if(!r.data)continue;
            RawBlock fresh;
            switch(group){
            case 0:{
                if(!car_track_valid(r.data,r.size))return false;
                std::uint32_t count=0;View(r.data,r.size).le32(0,count);
                auto total=8+count*16u;
                fresh.reset(copy_object_records(r.data,total,total,total));break;
            }
            case 1:case 2:fresh.reset(reinterpret_cast<BYTE*>(copy_player_part_keys(r.data,r.size)));break;
            case 3:fresh.reset(reinterpret_cast<BYTE*>(WideCopyCollisionTree(r.data,r.size)));break;
            case 4:fresh=copyTag(r);break;
            case 5:{
                auto stride=car_record_stride(i);if(!stride)continue;
                fresh.reset(copy_object_records(r.data,r.size,stride,stride));break;
            }
            case 6:fresh.reset(copy_object_records(r.data,r.size,0x74,0x74));break;
            }
            if(!fresh)return false;
            tables[group].blocks[i]=std::move(fresh);
        }
    }
    file->tracks=tables[0].publish(p.groups[0]);file->trackCount=p.groups[0].entries.size();
    file->partTextures1=reinterpret_cast<UINT**>(tables[1].publish(p.groups[1]));file->partTextures1Count=p.groups[1].entries.size();
    file->partTextures2=reinterpret_cast<UINT**>(tables[2].publish(p.groups[2]));file->partTextures2Count=p.groups[2].entries.size();
    file->colliders=reinterpret_cast<CollisionTreeNode**>(tables[3].publish(p.groups[3]));file->colliderCount=p.groups[3].entries.size();
    file->tags=reinterpret_cast<TagData**>(tables[4].publish(p.groups[4]));file->tagCount=p.groups[4].entries.size();
    file->recordTables=tables[5].publish(p.groups[5]);file->recordTableCount=p.groups[5].entries.size();
    file->boxParts=tables[6].publish(p.groups[6]);file->boxPartCount=p.groups[6].entries.size();
    return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
bool WideNormalizeMissionBin(MissionBin* mission,size_t size){
    using namespace jet2::xbox360::disc;
    static_assert(sizeof(MissionBin)==0x220&&sizeof(void*)==4);
    MissionBinPlan plan;if(!mission_bin_plan(mission,size,plan))return false;
    auto buffer=std::unique_ptr<BYTE,RawDelete>(static_cast<BYTE*>(operator new(size)));
    if(!buffer||!normalize_mission_bin(mission,size,plan,buffer.get()))return false;
    // Il buffer VirtualAlloc originale resta proprietario di tutti i puntatori.
    // Nessuna seconda chiamata a resolveMissionBinPtrs.
    for(const auto& item:plan.pointers){
        void* ptr=item.second?reinterpret_cast<BYTE*>(mission)+item.second:nullptr;
        memcpy(buffer.get()+item.first,&ptr,4);
    }
    memcpy(mission,buffer.get(),size);return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
CModel* WideMakeEnemyModel(UINT flags,ModelNode* data);
bool WideBuildEnemyBin(EnemyFile* rec,const void* bytes,size_t size){
    using namespace jet2::xbox360::disc;
    if(!rec||rec->partTextures||rec->animations||rec->collisions)return false;
    MapPlan p;if(!enemy_bin_plan(bytes,size,p))return false;
    BinTable tables[3];
    for(unsigned group=0;group<3;++group){
        if(!tables[group].build(p.groups[group]))return false;
        auto& entries=p.groups[group].entries;
        for(size_t i=0;i<entries.size();++i){
            auto r=entries[i];if(!r.data)continue;
            RawBlock fresh;
            switch(group){
            case 0:fresh.reset(reinterpret_cast<BYTE*>(copy_player_part_keys(r.data,r.size)));break;
            case 1:fresh.reset(reinterpret_cast<BYTE*>(WideLoadMotionCopy(r.data,r.size)));break;
            case 2:fresh.reset(reinterpret_cast<BYTE*>(WideCopyCollisionTree(r.data,r.size)));break;
            }
            if(!fresh)return false;
            tables[group].blocks[i]=std::move(fresh);
        }
    }
    rec->partTextures=reinterpret_cast<UINT**>(tables[0].publish(p.groups[0]));rec->partTexturesCount=p.groups[0].entries.size();
    rec->animations=reinterpret_cast<Motion**>(tables[1].publish(p.groups[1]));rec->animationCount=p.groups[1].entries.size();
    rec->collisions=reinterpret_cast<CollisionTreeNode**>(tables[2].publish(p.groups[2]));rec->collisionCount=p.groups[2].entries.size();
    return true;
}
bool WideBuildEnemyDat(EnemyFile* rec,UINT id,const UINT* flags,const void* bytes,size_t size){
    using namespace jet2::xbox360::disc;
    if(!rec||!flags||rec->textureKeys||rec->models)return false;
    MapPlan p;if(!enemy_dat_plan(bytes,size,id,p))return false;
    auto& t=p.groups[0].entries;auto& m=p.groups[1].entries;
    std::vector<std::unique_ptr<ModelNodes>> built(m.size());
    std::vector<std::unique_ptr<CModel>> models(m.size());
    for(size_t i=0;i<m.size();++i)if(m[i].data){
        built[i].reset(new ModelNodes(m[i].data,m[i].size));if(!built[i]||!built[i]->nodes)return false;
    }
    if(id==12&&(m.size()<=5||!built[5]))return false;
    std::unique_ptr<DWORD,RawDelete> tt(static_cast<DWORD*>(operator new(t.size()*sizeof(DWORD))));
    std::unique_ptr<CModel*,RawDelete> mt(static_cast<CModel**>(operator new(m.size()*sizeof(CModel*))));
    if((t.size()&&!tt)||(m.size()&&!mt))return false;
    TextureRefs refs;refs.keys.reserve(t.size());
    for(size_t i=0;i<t.size();++i){
        DWORD key=0xFFFFFFFF;if(t[i].data&&!refs.acquire(t[i].data,t[i].size,key))return false;tt.get()[i]=key;
    }
    for(size_t i=0;i<m.size();++i)if(built[i]){
        models[i].reset(WideMakeEnemyModel(flags[i],built[i]->nodes));
        if(!models[i])return false;
    }
    for(size_t i=0;i<m.size();++i)mt.get()[i]=models[i].release();
    rec->models=mt.release();rec->modelCount=m.size();rec->textureKeys=tt.release();rec->textureCount=t.size();refs.committed=true;return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
namespace {
struct EffectBinding {
    OwnedKeys keys;
    OwnedMotion motion;
    bool hasKeys=false,hasMotion=false;
};
std::map<ParticleParams*,EffectBinding> effectBindings;
bool effectDatPending[25]{};
bool effect_record_ids(int id,std::vector<int>& ids){
    if(id<0||id>=25||!g_effectRecordIds[id])return false;
    constexpr unsigned limits[]={14,14,30,18,4,14,38,4,6,7,4,4,6,6,10,3,3,6,9,6,7,7,11,8,3};
    for(unsigned i=0;i<limits[id];++i){
        int index=g_effectRecordIds[id][i];if(index<0)return !ids.empty();
        if(index>=137||std::find(ids.begin(),ids.end(),index)!=ids.end())return false;
        ids.push_back(index);
    }
    return false;
}
struct StagedEffects {
    std::vector<std::unique_ptr<ParticleParams>> params;
    std::vector<std::unique_ptr<CModel>> models;
};
}
bool WideEffectPending(int id){return id>=0&&id<25&&effectDatPending[id];}
void WideClearEffectPending(int id){if(id>=0&&id<25)effectDatPending[id]=false;}
void WideReleaseEffectBinding(ParticleParams* p){effectBindings.erase(p);}

// Event records are independent of g_effectSharedRecords. Own each list until
// the complete DAT section has passed validation and model construction.
bool WideBuildEventEffects(EffectRecordList** lists,UINT* count,const void* bytes,size_t size){
    using namespace jet2::xbox360::disc;
    if(!lists||!count||*lists||*count)return false;
    std::vector<EffectRecordPlan> plan;std::vector<EffectBinRecordPlan> unused;
    if(!event_effect_plan(bytes,size,false,0,plan,unused))return false;
    TextureRefs refs;std::vector<StagedEffects> staged(plan.size());
    for(size_t i=0;i<plan.size();++i){
        auto& dst=staged[i];auto& r=plan[i];dst.params.resize(r.params.size());dst.models.resize(r.params.size());
        for(size_t j=0;j<r.params.size();++j){
            dst.params[j].reset(new ParticleParams);auto p=dst.params[j].get();
            if(!p||!effect_params_native(r.params[j],p))return false;
            if(p->textureIndex<r.textures.size()){
                auto t=r.textures[p->textureIndex];if(!t.data||!refs.acquire(t.data,t.size,p->textureKey))return false;
            }
            if(p->meshIndex<r.models.size()){
                auto m=r.models[p->meshIndex];if(!m.data)return false;
                ModelNodes nodes(m.data,m.size);if(!nodes.nodes)return false;
                dst.models[j].reset(new CModel);p->mesh=dst.models[j].get();if(!p->mesh)return false;
                auto model=p->mesh;model->stage1Transform.x=model->stage1Transform.y=0.25f;
                model->stage1Transform.z=model->stage1Transform.w=0.0f;model->flags|=2;
                if(p->stage1Textured){
                    if(p->secondBuffer==1)model->CreateWithOutline(g_pMGameGLInterface,g_drawFactory,nodes.nodes);
                    else model->Create(g_pMGameGLInterface,g_drawFactory,nodes.nodes);
                    model->stage1Key=TextureKeyForKind(0);
                    if(model->wholeMesh){model->drawMode=4;model->shaderIndex=1;}else model->drawMode=1;
                }else{
                    model->Create(g_pMGameGLInterface,g_drawFactory,nodes.nodes);
                    if(model->wholeMesh){model->drawMode=3;model->shaderIndex=1;}else model->drawMode=0;
                }
            }
        }
    }

    if(plan.empty())return true;
    auto out=static_cast<EffectRecordList*>(operator new(plan.size()*sizeof(EffectRecordList)));if(!out)return false;
    memset(out,0,plan.size()*sizeof(EffectRecordList));
    for(size_t i=0;i<plan.size();++i){
        auto& d=staged[i];ParticleParams* head=nullptr;
        for(size_t j=d.params.size();j>0;--j){
            auto p=d.params[j-1].release();p->mesh=d.models[j-1].release();p->next=head;head=p;
        }
        out[i].records=head;
    }
    refs.committed=true;*lists=out;*count=static_cast<UINT>(plan.size());return true;
}
bool WideBindEventEffects(EffectRecordList* lists,UINT count,const void* bytes,size_t size){
    using namespace jet2::xbox360::disc;
    if(count&&!lists)return false;
    std::vector<EffectRecordPlan> unused;std::vector<EffectBinRecordPlan> plan;
    if(!event_effect_plan(bytes,size,true,count,unused,plan))return false;
    std::map<ParticleParams*,EffectBinding> staged;
    for(size_t i=0;i<count;++i){
        auto& r=plan[i];if(!lists[i].records)return false;
        for(auto p=lists[i].records;p;p=p->next)if(p->mesh){
            auto& bind=staged[p];
            if(p->meshIndex<r.keys.size()){
                auto k=r.keys[p->meshIndex];bind.hasKeys=true;
                if(k.data){bind.keys.reset(copy_player_part_keys(k.data,k.size));if(!bind.keys)return false;}
            }
            if(p->meshIndex<r.motions.size()){
                auto m=r.motions[p->meshIndex];bind.hasMotion=true;
                if(m.data){bind.motion.reset(WideLoadMotionCopy(m.data,m.size));if(!bind.motion)return false;}
            }
        }
    }
    for(auto& it:staged){
        auto p=it.first;auto& prior=effectBindings[p];auto& fresh=it.second;
        if(fresh.hasKeys){prior.keys=std::move(fresh.keys);p->mesh->partTextures=prior.keys.get();}
        if(fresh.hasMotion){prior.motion=std::move(fresh.motion);p->meshFrames=prior.motion.get();}
    }
    return true;
}

bool WideLoadEffects(int id,void** buffer,size_t size){
    using namespace jet2::xbox360::disc;
    static_assert(sizeof(ParticleParams)==0x66C);
    if(!buffer||!*buffer||id<0||id>=25)return false;
    if(g_effectFileStates[id].loaded||effectDatPending[id]){VirtualFree(*buffer,0,MEM_RELEASE);*buffer=NULL;return true;}
    std::vector<int> ids;if(!effect_record_ids(id,ids))return false;
    EffectDatPlan plan;if(!effect_dat_plan(*buffer,size,id<=5,ids.size(),plan))return false;
    TextureRefs refs;DWORD stage[2]{};
    for(size_t i=0;i<plan.stageTextures.size();++i){
        auto t=plan.stageTextures[i];if(!t.data||!refs.acquire(t.data,t.size,stage[i]))return false;
    }
    std::vector<StagedEffects> staged(ids.size());
    for(size_t i=0;i<ids.size();++i){
        auto index=ids[i];if(g_effectSharedRecords[index].records)continue;
        auto& dst=staged[i];auto& r=plan.records[i];dst.params.resize(r.params.size());dst.models.resize(r.params.size());
        for(size_t j=0;j<r.params.size();++j){
            dst.params[j].reset(new ParticleParams);auto p=dst.params[j].get();
            if(!p||!effect_params_native(r.params[j],p))return false;
            if(p->textureIndex<r.textures.size()){
                auto t=r.textures[p->textureIndex];if(!t.data||!refs.acquire(t.data,t.size,p->textureKey))return false;
            }
            if(p->meshIndex<r.models.size()){
                auto m=r.models[p->meshIndex];if(!m.data)return false;
                ModelNodes nodes(m.data,m.size);if(!nodes.nodes)return false;
                dst.models[j].reset(new CModel);p->mesh=dst.models[j].get();if(!p->mesh)return false;
                auto model=p->mesh;model->stage1Transform.x=model->stage1Transform.y=0.25f;
                model->stage1Transform.z=model->stage1Transform.w=0.0f;model->flags|=2;
                if(p->stage1Textured){
                    if(p->secondBuffer==1)model->CreateWithOutline(g_pMGameGLInterface,g_drawFactory,nodes.nodes);
                    else model->Create(g_pMGameGLInterface,g_drawFactory,nodes.nodes);
                    model->stage1Key=TextureKeyForKind(0);
                    if(model->wholeMesh){model->drawMode=4;model->shaderIndex=1;}else model->drawMode=1;
                }else{
                    model->Create(g_pMGameGLInterface,g_drawFactory,nodes.nodes);
                    if(model->wholeMesh){model->drawMode=3;model->shaderIndex=1;}else model->drawMode=0;
                }
            }
        }
    }
    // Pubblicazione atomica: nessun riferimento condiviso toccato prima del preflight.
    if(id<=5)memcpy(g_effectFileStates[id].textures,stage,sizeof(stage));
    for(size_t i=0;i<ids.size();++i){
        auto index=ids[i];auto& dst=staged[i];auto& shared=g_effectSharedRecords[index];
        if(!shared.records){
            ParticleParams* head=nullptr;
            for(size_t j=dst.params.size();j>0;--j){
                auto p=dst.params[j-1].release();p->mesh=dst.models[j-1].release();p->next=head;head=p;
            }
            shared.records=head;
            for(unsigned j=0;j<133;++j){
                if(g_effectKinds[j].recordIndex==index){
                    g_effectKinds[j].settings=head;
                    if(head->stage1Textured==1)for(auto p=head;p;p=p->next)if(p->mesh){
                        p->mesh->stage1Key=TextureKeyForKind(g_effectKinds[j].kind);
                        p->mesh->stage1Transform.x=p->mesh->stage1Transform.y=g_effectKinds[j].scale;
                        p->mesh->stage1Transform.z=p->mesh->stage1Transform.w=0.0f;
                    }
                }
                if(g_effectKinds[j].secondRecordIndex==index)g_effectKinds[j].endSettings=head;
            }
        }
        ++shared.references;
    }
    refs.committed=true;effectDatPending[id]=true;VirtualFree(*buffer,0,MEM_RELEASE);*buffer=NULL;return true;
}
bool WideRetainEffectBin(int id,void** buffer,size_t size){
    using namespace jet2::xbox360::disc;
    if(!buffer||!*buffer||id<0||id>=25)return false;
    if(g_effectFileStates[id].loaded){VirtualFree(*buffer,0,MEM_RELEASE);*buffer=NULL;return true;}
    if(!effectDatPending[id])return false;
    std::vector<int> ids;if(!effect_record_ids(id,ids))return false;
    std::vector<EffectBinRecordPlan> plan;
    if(!effect_bin_plan(*buffer,size,ids.size(),plan))return false;
    std::map<ParticleParams*,EffectBinding> staged;
    for(size_t i=0;i<ids.size();++i){
        auto& r=plan[i];auto records=g_effectSharedRecords[ids[i]].records;if(!records)return false;
        for(auto p=records;p;p=p->next)if(p->mesh){
            // Le copie appartengono al ParticleParams condiviso, non al BIN
            // del singolo file che può essere liberato mentre altri lo usano.
            auto& bind=staged[p];
            if(p->meshIndex<r.keys.size()){
                auto k=r.keys[p->meshIndex];bind.hasKeys=true;
                if(k.data){bind.keys.reset(copy_player_part_keys(k.data,k.size));if(!bind.keys)return false;}
            }
            if(p->meshIndex<r.motions.size()){
                auto m=r.motions[p->meshIndex];bind.hasMotion=true;
                if(m.data){bind.motion.reset(WideLoadMotionCopy(m.data,m.size));if(!bind.motion)return false;}
            }
        }
    }
    for(auto& it:staged){
        auto p=it.first;auto& prior=effectBindings[p];auto& fresh=it.second;
        if(fresh.hasKeys){prior.keys=std::move(fresh.keys);p->mesh->partTextures=prior.keys.get();}
        if(fresh.hasMotion){prior.motion=std::move(fresh.motion);p->meshFrames=prior.motion.get();}
    }
    g_effectFileStates[id].file=*buffer;*buffer=NULL;g_effectFileStates[id].loaded=TRUE;effectDatPending[id]=false;return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
bool WideBuildMiscDat(MiscFiles* misc,const void* data,size_t size){
    using namespace jet2::xbox360::disc;
    if(!misc||misc->textureCount||misc->gizaModels[0]||misc->shadowModels[0])return false;
    for(unsigned i=0;i<18;++i)if(misc->models[i]||misc->partTextures[i])return false;
    MiscDatPlan p;if(!misc_dat_plan(data,size,p))return false;
    OwnedKeys keys[18],gizaKey,shadowKey;
    std::unique_ptr<ModelNodes> built[18],gizaBuilt,shadowBuilt;
    std::unique_ptr<CModel> models[18];std::unique_ptr<CGizaModel> giza;std::unique_ptr<CShadowModel> shadow;
    for(size_t i=0;i<p.groups[2].size();++i)if(p.groups[2][i].data){
        auto r=p.groups[2][i];keys[i].reset(copy_player_part_keys(r.data,r.size));if(!keys[i])return false;
    }
    for(size_t i=0;i<p.groups[3].size();++i)if(p.groups[3][i].data){
        auto r=p.groups[3][i];built[i].reset(new ModelNodes(r.data,r.size));if(!built[i]||!built[i]->nodes)return false;
    }
    auto oneKey=[&](unsigned group,OwnedKeys& ptr){
        if(p.groups[group].empty()||!p.groups[group][0].data)return true;
        auto r=p.groups[group][0];ptr.reset(copy_player_part_keys(r.data,r.size));return ptr!=nullptr;
    };
    auto oneBuilt=[&](unsigned group,std::unique_ptr<ModelNodes>& ptr){
        if(p.groups[group].empty()||!p.groups[group][0].data)return true;
        auto r=p.groups[group][0];ptr.reset(new ModelNodes(r.data,r.size));return ptr&&ptr->nodes;
    };
    if(!oneKey(4,gizaKey)||!oneBuilt(5,gizaBuilt)||!oneKey(6,shadowKey)||!oneBuilt(7,shadowBuilt))return false;
    TextureRefs refs;DWORD tex1[3]{},tex2[10]{};
    for(size_t i=0;i<p.groups[0].size();++i){auto r=p.groups[0][i];if(r.data&&!refs.acquire(r.data,r.size,tex1[i]))return false;}
    for(size_t i=0;i<p.groups[1].size();++i){auto r=p.groups[1][i];if(r.data&&!refs.acquire(r.data,r.size,tex2[i]))return false;}
    for(unsigned i=0;i<18;++i)if(built[i]){
        models[i].reset(new CModel);auto m=models[i].get();if(!m)return false;
        m->flags|=8;m->stage1Key=TextureKeyForKind(0);m->partTextures=keys[i].get();
        if(misc_model_skin(i))m->flags|=2;
        if(i==0x11)m->flags|=0x40;
        if(misc_model_outline(i))m->CreateWithOutline(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
        else m->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
        auto mode=misc_model_mode(i);if(mode>=0)m->drawMode=mode;
    }
    if(gizaBuilt){
        giza.reset(new CGizaModel);if(!giza)return false;
        giza->Create(g_pMGameGLInterface,g_drawFactory,gizaBuilt->nodes);giza->partTextures=gizaKey.get();giza->stage1Key=TextureKeyForKind(0);
        if(models[0])models[0]->flags|=8;
    }
    if(shadowBuilt){
        shadow.reset(new CShadowModel);if(!shadow)return false;
        shadow->flags|=2;shadow->Create(g_pMGameGLInterface,g_drawFactory,shadowBuilt->nodes);shadow->partTextures=shadowKey.get();
        if(models[0])models[0]->flags|=8;
    }
    for(unsigned i=0;i<18;++i){misc->models[i]=models[i].release();misc->partTextures[i]=keys[i].release();}
    misc->gizaModels[0]=giza.release();misc->gizaPartTextures[0]=gizaKey.release();
    misc->shadowModels[0]=shadow.release();misc->shadowPartTextures[0]=shadowKey.release();
    memcpy(misc->textureKeysFirst,tex1,sizeof(tex1));memcpy(misc->textures,tex2,sizeof(tex2));
    misc->textureCount=p.groups[1].size();refs.committed=true;return true;
}
#endif

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
namespace {
using namespace jet2::xbox360::disc;
CGraffitiMenu* markMenu(){return static_cast<CGraffitiMenu*>(g_lpActMan->GetAction(eACTID_GRAFFITIMENU));}
template<size_t N>
bool markKeys(const void* data,size_t size,UINT* (&out)[N]){
    MarkPlan p;if(!mark_plan(data,size,MarkPayload::Keys,N,p))return false;
    std::vector<OwnedKeys> keys(p.records.size());
    for(size_t i=0;i<keys.size();++i)if(p.records[i].data){
        auto r=p.records[i];keys[i].reset(copy_player_part_keys(r.data,r.size));if(!keys[i])return false;
    }
    for(size_t i=0;i<N;++i){
        out[i]=i<keys.size()?keys[i].release():nullptr;
        if(out[i])WideOwn(p.records[i].data,out[i]);
    }
    return true;
}
template<size_t N>
bool markModels(const void* data,size_t size,unsigned group,CModel* (&out)[N],UINT* (&keys)[N],CModel** second=nullptr){
    MarkPlan p;if(!mark_plan(data,size,MarkPayload::Model,N,p))return false;
    std::vector<std::unique_ptr<ModelNodes>> built(p.records.size());
    std::vector<std::unique_ptr<CModel>> models(p.records.size()),extras(p.records.size());
    for(size_t i=0;i<built.size();++i)if(p.records[i].data){
        auto r=p.records[i];built[i].reset(new ModelNodes(r.data,r.size));if(!built[i]||!built[i]->nodes)return false;
    }
    for(size_t i=0;i<built.size();++i)if(built[i]){
        models[i].reset(new CModel);auto m=models[i].get();if(!m)return false;
        if(second){
            m->flags|=0x10;m->outlineWidth=0.04f;m->outlineDepth=0.08f;
            m->CreateWithOutline(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
            extras[i].reset(new CModel);if(!extras[i])return false;
            extras[i]->flags|=0x40;extras[i]->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
            m->flags&=~1;
        }else{
            if(mark_flat(group,i)){m->flags|=0x40;m->alphaOverride=1.0f;}
            m->Create(g_pMGameGLInterface,g_drawFactory,built[i]->nodes);
        }
        m->partTextures=keys[i];
    }
    for(size_t i=0;i<N;++i){
        out[i]=i<models.size()?models[i].release():nullptr;
        if(second)second[i]=i<extras.size()?extras[i].release():nullptr;
    }
    return true;
}
}
bool WideBuildMarkKeys(unsigned group,const void* data,size_t size){
    auto menu=markMenu();if(!menu)return false;
    switch(group){
    case 0:return markKeys(data,size,menu->listKeys);
    case 1:return markKeys(data,size,menu->modelKeys);
    case 2:return markKeys(data,size,menu->wallKeys);
    case 3:return markKeys(data,size,menu->keyboardKeysA);
    case 4:return markKeys(data,size,menu->keyboardKeysB);
    case 5:return markKeys(data,size,menu->font1Keys);
    default:return false;
    }
}
bool WideBuildMarkModels(unsigned group,const void* data,size_t size){
    auto menu=markMenu();if(!menu)return false;
    switch(group){
    case 0:return markModels(data,size,0,menu->listModels,menu->listKeys);
    case 1:return markModels(data,size,1,menu->models,menu->modelKeys);
    case 2:return markModels(data,size,2,menu->wallModels,menu->wallKeys);
    case 3:return markModels(data,size,3,menu->keyboard,menu->keyboardKeysA);
    case 5:return markModels(data,size,5,menu->font1Models,menu->font1Keys,menu->font1Models2);
    default:return false;
    }
}
bool WideBuildMarkTextures(const void* data,size_t size){
    auto menu=markMenu();if(!menu)return false;
    MarkPlan p;if(!mark_plan(data,size,MarkPayload::Texture,65536,p)||!mark_texture_counts(p))return false;
    DWORD stage[4],t1[80],t2[80],t5[80];std::fill_n(stage,4,0xFFFFFFFFu);
    std::fill_n(t1,80,0xFFFFFFFFu);std::fill_n(t2,80,0xFFFFFFFFu);std::fill_n(t5,80,0xFFFFFFFFu);
    TextureRefs refs;unsigned counts[7]{};
    for(size_t i=0;i<p.records.size();++i)if(p.records[i].data){
        auto r=p.records[i];DWORD key=0;if(!refs.acquire(r.data,r.size,key))return false;
        auto bucket=mark_texture_bucket(i);
        if(bucket<4)stage[bucket]=key;else if(bucket==4)t2[counts[4]++]=key;else if(bucket==5)t1[counts[5]++]=key;else t5[counts[6]++]=key;
    }
    memcpy(menu->backgroundTextures,stage,sizeof(stage));memcpy(menu->textures1,t1,sizeof(t1));memcpy(menu->textures2,t2,sizeof(t2));memcpy(menu->textures5,t5,sizeof(t5));
    std::fill_n(menu->textures3,14,0xFFFFFFFFu);refs.committed=true;return true;
}
bool WideBuildMarkMotions(const void* data,size_t size){
    auto menu=markMenu();if(!menu)return false;
    MarkPlan p;if(!mark_plan(data,size,MarkPayload::Motion,5,p))return false;
    std::vector<OwnedMotion> motions(p.records.size());
    for(size_t i=0;i<motions.size();++i)if(p.records[i].data){
        auto r=p.records[i];motions[i].reset(WideLoadMotionCopy(r.data,r.size));if(!motions[i])return false;
    }
    for(unsigned i=0;i<5;++i){
        menu->motionDat[i]=i<motions.size()?motions[i].release():nullptr;
        if(menu->motionDat[i])WideOwn(p.records[i].data,menu->motionDat[i]);
    }
    return true;
}
bool WideBuildMarkCamera(const void* data,size_t size){
    static_assert(sizeof(CameraBlock)==0x40);
    auto menu=markMenu();if(!menu)return false;
    MarkPlan p;if(!mark_plan(data,size,MarkPayload::Camera,2,p))return false;
    RawBlock fixed;std::unique_ptr<CameraAnim,RawDelete> anim;
    if(!p.records.empty()&&p.records[0].data){
        auto r=p.records[0];fixed.reset(copy_object_records(r.data+8,0x40,0x40,0x40));if(!fixed)return false;
        auto cam=reinterpret_cast<CameraBlock*>(fixed.get());
        cam->position.z=-cam->position.z;cam->target.z=-cam->target.z;cam->nearZ=-cam->nearZ;cam->farZ=-cam->farZ;
    }
    if(p.records.size()>1&&p.records[1].data){
        auto r=p.records[1];anim.reset(build_camera_copy<CameraAnim,CameraPath,CameraKeyVector,CameraKeyValue>(r.data+8,r.size-8));if(!anim)return false;
    }
    menu->cameraDat0=reinterpret_cast<CameraBlock*>(fixed.release());menu->cameraDat1=anim.release();
    if(menu->cameraDat0)WideOwn(p.records[0].data,menu->cameraDat0);
    if(menu->cameraDat1)WideOwn(p.records[1].data,menu->cameraDat1);
    return true;
}
#endif
