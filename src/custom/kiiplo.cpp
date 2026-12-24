// SPDX-License-Identifier: CC0-1.0
// Puts a kiiplo (kiiplo_model.cpp) in the place of Sly's cane wherever a level has it: in his hand, on his back
// while he climbs, and in the scenes and vehicles with a Sly of their own. The level's model is read as it is,
// told by its size, and forgotten; the kiiplo is written out in the level data's format and read in its stead. The
// trail it leaves is silver like it. The model that casts Sly's shadow has the cane too, as one mesh with his hand:
// its triangles are switched off and the kiiplo added.
#include "common.h"
#include "buffered_stream.h"
#include "kiiplo.h"
#include "material.h"
#include "font.h"
#include "fpu.h"
#include "gs_registers.h"
#include "level_data_ids.h"
#include "libm.h"
#include "model_part.h"
#include "placed_model_parts.h"
#include "placed_object.h"
#include "scalar_math.h"
#include "shapes.h"
#include "texture_set.h"
#include "vu_programs.h"
#include "functions/buffered_stream.h"
#include "functions/heap.h"
#include "functions/material.h"
#include "functions/memory_copy.h"
#include "functions/memory_set.h"
#include "functions/placed_object_model.h"
#include "functions/texture_upload.h"

// What a model of the level data has of the cane.
enum CanePiece {
    CANE_PIECE_WITH_GRIP,   // the whole cane or its shaft: the kiiplo takes its place
    CANE_PIECE_HOOK,        // the hook of a cane in two pieces, a child of the shaft: nothing takes its place
};

// A model of the cane in the level data, told by its first part's bounding sphere, the radius and the center's x (an
// alarm box has the radius of one of them); and the frame it is modeled in, null for the cane's own.
struct LevelCane {
    f32 radius;
    f32 centerX;
    s32 piece;
    const Mat4A* frame;
    f32 scale;              // of the frame
};

// How far a sphere read may be from the table's: the levels' copies differ in the last digits.
#define CANE_SPHERE_TOLERANCE 0.01f

// The cane of "A Temporary Truce" that is 2.4 times the size.
static const Mat4A s_largeCaneFrame = { {
    { 2.4f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 2.4f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 2.4f, 0.0f },
    { 0.0f, 0.0f, 0.0f, 1.0f },
} };

// The large, leaning cane of Paris.
static const Mat4A s_parisCaneFrame = { {
    { 2.17492f, 0.4137f, 1.05431f, 0.0f },
    { 1.09843f, -1.32674f, -1.74534f, 0.0f },
    { 0.27598f, 2.0203f, -1.36206f, 0.0f },
    { -1.069f, 1.096f, 1.734f, 1.0f },
} };

static const LevelCane s_levelCanes[] = {
    { 46.746f, 7.88f, CANE_PIECE_WITH_GRIP, NULL, 1.0f },
    { 35.387f, -20.56f, CANE_PIECE_HOOK, NULL, 1.0f },
    { 80.664f, 41.8f, CANE_PIECE_WITH_GRIP, NULL, 1.0f },
    { 74.297f, 48.17f, CANE_PIECE_WITH_GRIP, NULL, 1.0f },
    { 193.595f, 100.31f, CANE_PIECE_WITH_GRIP, &s_largeCaneFrame, 2.4f },
    { 114.871f, 18.23f, CANE_PIECE_WITH_GRIP, &s_parisCaneFrame, 2.4521f },
    { 87.304f, -44.64f, CANE_PIECE_HOOK, NULL, 1.0f },
};

// The brightness of the level's own canes (ModelStrip::litScale).
#define KIIPLO_LIT_SCALE 45
// The room a written model is given; the largest takes less than half.
#define KIIPLO_STREAM_BYTES 0x8000
#define KIIPLO_STREAM_ALIGNMENT 4

// Writes a model in the level data's format (ReadPlacedObjectModel reads it).
struct ModelStreamWriter {
    u8* begin;
    u8* to;

    ModelStreamWriter(u8* memory) : begin(memory), to(memory) {}

    void Bytes(const void* from, s32 size)
    {
        CopyBytes(to, from, size);
        to += size;
    }
    void Byte(s32 value) { *to++ = value; }
    void Half(s32 value)
    {
        Byte(value);
        Byte(value >> 8);
    }
    void Sphere(const f32* center, f32 radius)
    {
        Bytes(center, 3 * sizeof(f32));
        Bytes(&radius, sizeof(radius));
    }
    void Align()
    {
        while ((to - begin) % KIIPLO_STREAM_ALIGNMENT != 0) {
            Byte(0);
        }
    }
};

// The key of the kiiplo's material, which no level has.
#define MATERIAL_KEY_KIIPLO (-2)
// The quadwords of a lit pass's packet, as in material.cpp: two GIF tags and six registers.
#define LIT_PACKET_QUADWORDS 8

// Adds the kiiplo's palettes, image and material after the level's own, as resident as Sly's.
void AddKiiploMaterial(void)
{
    Material* material = &g_materials[g_materialCount++];
    material->kind = MATERIAL_KIND_LIT;
    material->flags = MATERIAL_FLAG_TEXTURED;
    material->key = MATERIAL_KEY_KIIPLO;
    FillMemory(material->color, 0xFF, sizeof(material->color));
    material->imageMask = IMAGE_MASK_RESIDENT;
    material->thirdPassMaterialKey = MATERIAL_KEY_NONE;
    material->textureSetCount = 1;
    material->frameCount = 1;

    TextureSet* textures = (TextureSet*)AllocateZeroedFrontMemory(sizeof(TextureSet));
    material->textureSets = textures;
    textures->material = material;
    textures->flags = TEXTURE_SET_CLAMP_U | TEXTURE_SET_CLAMP_V;
    textures->imageCount = 1;
    textures->images = (ImageRecord**)AllocateFrontMemory(sizeof(ImageRecord*));
    textures->paletteCount = KIIPLO_PALETTE_COUNT;
    textures->palettes = (PaletteRecord**)AllocateFrontMemory(KIIPLO_PALETTE_COUNT * sizeof(PaletteRecord*));

    ImageRecord* image = &g_images[g_imageCount++];
    g_imageSlotCount++;
    image->width = KIIPLO_IMAGE_WIDTH;
    image->height = KIIPLO_IMAGE_HEIGHT;
    image->flags = IMAGE_MASK_RESIDENT;
    image->pixelFormat = GS_PSMT4;
    image->bufferWidth = 2;
    image->bumpSize = 1;
    image->bytes = KIIPLO_IMAGE_WIDTH * KIIPLO_IMAGE_HEIGHT / 2;
    image->data = (u8*)g_kiiploImagePixels;
    image->blockCount = image->bytes / sizeof(Quad16);
    textures->images[0] = image;

    for (s32 i = 0; i < KIIPLO_PALETTE_COUNT; i++) {
        PaletteRecord* palette = &g_palettes[g_paletteCount++];
        g_paletteSlotCount++;
        palette->flags = IMAGE_MASK_RESIDENT;
        palette->colorCount = KIIPLO_PALETTE_COLORS;
        palette->bumpSize = 1;
        palette->data = (u8*)g_kiiploPalettes[i];
        palette->blockCount = KIIPLO_PALETTE_COLORS * sizeof(Rgba) / sizeof(Quad16);
        textures->palettes[i] = palette;
    }

    // The trail's material is nothing else's: its yellow becomes silver, its alpha stays.
    Material* trail = FindMaterial(CANE_TRAIL_MATERIAL);
    if (trail) {
        trail->color[0] = 222;
        trail->color[1] = 232;
        trail->color[2] = 248;
    }

    // Room for the packets of its passes, which BuildMaterialPackets writes.
    material->passCount = KIIPLO_PALETTE_COUNT;
    material->passes = (MaterialPass*)AllocateZeroedFrontMemory(material->passCount * sizeof(MaterialPass));
    for (s32 i = 0; i < material->passCount; i++) {
        material->passes[i].frameQuadwords = LIT_PACKET_QUADWORDS;
        material->passes[i].frames = (Quad16*)AllocateZeroedFrontMemory(LIT_PACKET_QUADWORDS * sizeof(Quad16));
    }
}

// What the kiiplo takes over from the model it replaces.
struct ReplacedCane {
    s32 skinned;
    s32 drawGroup;
    s32 flags;
    s32 hasOutline;
    s32 outlineDrawGroup;
    s32 outlineFlags;
};

// Writes the fields a part begins with, up to its strips.
static void WritePartHeader(ModelStreamWriter* writer, s32 drawGroup, s32 flags)
{
    writer->Half(0);        // no optional fields (ModelPartReadFlag)
    writer->Sphere(&g_kiiploCenter.x, g_kiiploRadius);
    writer->Half(0);        // never used
    writer->Byte(0);        // does not turn to the camera
    writer->Byte(drawGroup);
    writer->Byte(flags);
}

static void WriteStrip(ModelStreamWriter* writer, const KiiploStrip* strip, s32 material)
{
    writer->Sphere(strip->center, strip->radius);
    writer->Byte(strip->positionCount);
    writer->Byte(strip->normalCount);
    writer->Byte(0);        // no tints
    writer->Byte(strip->coordCount);
    writer->Byte(strip->vertexCount);
    writer->Align();
    writer->Bytes(strip->positions, strip->positionCount * sizeof(Vec3));
    writer->Bytes(strip->normals, strip->normalCount * sizeof(Vec3));
    writer->Bytes(strip->coords, strip->coordCount * sizeof(MeshUv));
    writer->Bytes(strip->vertices, strip->vertexCount * sizeof(VertexRefs));
    writer->Half(material);
    writer->Byte(KIIPLO_LIT_SCALE);
    writer->Byte(0);        // no bones
}

// Where the cane's frame is in the model of Sly's shadow, whose axes it shares.
static const Vec3 s_caneInShadow = { -25.317f, -87.535f, 42.04f };

// Writes a strip for the shadow: the positions alone, in the shadow's frame, all of them moved by one bone.
static void WriteShadowStrip(ModelStreamWriter* writer, const KiiploStrip* strip, s32 material, s32 bone)
{
    f32 center[3];
    center[0] = strip->center[0] + s_caneInShadow.x;
    center[1] = strip->center[1] + s_caneInShadow.y;
    center[2] = strip->center[2] + s_caneInShadow.z;
    writer->Sphere(center, strip->radius);
    writer->Byte(strip->positionCount);
    writer->Byte(0);        // no normals
    writer->Byte(0);        // no tints
    writer->Byte(0);        // no texture coordinates
    writer->Byte(strip->vertexCount);
    writer->Align();
    for (s32 i = 0; i < strip->positionCount; i++) {
        Vec3 position;
        position.x = strip->positions[i].x + s_caneInShadow.x;
        position.y = strip->positions[i].y + s_caneInShadow.y;
        position.z = strip->positions[i].z + s_caneInShadow.z;
        writer->Bytes(&position, sizeof(position));
    }
    for (s32 i = 0; i < strip->vertexCount; i++) {
        VertexRefs refs = strip->vertices[i];
        refs.nrm = VERTEX_REF_NONE;
        refs.uv = VERTEX_REF_NONE;
        writer->Bytes(&refs, sizeof(refs));
    }
    writer->Half(material);
    writer->Byte(0);        // not lit
    writer->Byte(1);
    writer->Byte(bone);
    f32 weight = 1.0f;
    for (s32 i = 0; i < strip->positionCount; i++) {
        writer->Bytes(&weight, sizeof(weight));
    }
}

static void WriteOutline(ModelStreamWriter* writer, const KiiploOutline* outline)
{
    writer->Byte(outline->positionCount);
    writer->Bytes(outline->positions, outline->positionCount * sizeof(Vec3));
    writer->Byte(outline->edgeCount);
    writer->Bytes(outline->edges, outline->edgeCount * sizeof(KiiploOutlineEdge));
    writer->Byte(0);        // no bones
}

// Writes the model: a part with the strips and, when the level's has one, a part with the outlines.
static void WriteKiiploModel(ModelStreamWriter* writer, const ReplacedCane* replaced)
{
    writer->Byte(replaced->skinned);
    writer->Byte(0);        // never used
    writer->Byte(0);        // no bones
    writer->Byte(0);        // no morph weights
    writer->Half(replaced->hasOutline ? 2 : 1);
    WritePartHeader(writer, replaced->drawGroup, replaced->flags);
    writer->Half(g_kiiploStripCount);
    for (s32 i = 0; i < g_kiiploStripCount; i++) {
        WriteStrip(writer, &g_kiiploStrips[i], g_materialCount - 1);  // AddKiiploMaterial put it last
    }
    writer->Half(0);        // no outlines
    if (replaced->hasOutline) {
        WritePartHeader(writer, replaced->outlineDrawGroup, replaced->outlineFlags);
        writer->Half(0);    // no strips
        writer->Half(g_kiiploOutlineCount);
        for (s32 i = 0; i < g_kiiploOutlineCount; i++) {
            WriteOutline(writer, &g_kiiploOutlines[i]);
        }
    }
}

// Finds which cane of the level data a model is; null for any other model.
static const LevelCane* FindLevelCane(const PlacedObjectModel* model)
{
    if (model->partCount == 0) {
        return NULL;
    }
    const ModelPart* part = &model->parts[0];
    for (u32 i = 0; i < ARRAY_COUNT(s_levelCanes); i++) {
        if (fabsf(part->radius - s_levelCanes[i].radius) < CANE_SPHERE_TOLERANCE
            && fabsf(part->pos.x - s_levelCanes[i].centerX) < CANE_SPHERE_TOLERANCE) {
            return &s_levelCanes[i];
        }
    }
    return NULL;
}

// Puts a part of the kiiplo in the frame the level's cane was modeled in.
static void PlaceKiiploPart(ModelPart* part, const LevelCane* cane)
{
    const Mat4A* frame = cane->frame;
    part->matrix = (Mat4A*)CopyToFrontMemory(sizeof(Mat4A), (void*)frame);
    f32 x = part->pos.x;
    f32 y = part->pos.y;
    f32 z = part->pos.z;
    part->pos.x = x * frame->m[0][0] + y * frame->m[1][0] + z * frame->m[2][0] + frame->m[3][0];
    part->pos.y = x * frame->m[0][1] + y * frame->m[1][1] + z * frame->m[2][1] + frame->m[3][1];
    part->pos.z = x * frame->m[0][2] + y * frame->m[1][2] + z * frame->m[2][2] + frame->m[3][2];
    part->radius *= cane->scale;
}

// Tells the cane from the hand that holds it in the shadow's mesh, where they are one: it is what lies before or
// behind the fist.
static s32 IsCaneInShadow(const Vec4* position)
{
    f32 x = position->x - s_caneInShadow.x;
    f32 y = position->y - s_caneInShadow.y;
    f32 z = position->z - s_caneInShadow.z;
    return x > -50.0f && x < 115.0f && (x < 8.0f || x > 36.0f) && y > -20.0f && y < 40.0f && z > -9.0f && z < 16.0f;
}

// Switches off the triangles of the cane in a strip of the shadow, in the packet BuildStripMeshPacket made: after
// the header the VIF codes of a cycle and of the texture coordinates, those, and the code of the positions.
static void HideCaneInShadow(ModelStrip* strip, f32 notDrawn)
{
    u32* codes = (u32*)(strip->unpack + 1);
    s32 vertexCount = (codes[1] >> 16) & 0xFF;
    Vec4* position = (Vec4*)((u8*)(codes + 3) + vertexCount * sizeof(Vec3));
    s32 left = 0;           // the triangles the last of the cane's vertices is still in
    for (s32 i = 0; i < vertexCount; i++, position++) {
        if (IsCaneInShadow(position)) {
            left = 3;
        }
        if (left > 0) {
            position->w = notDrawn;
            left--;
        }
    }
}

// Changes the cane for the kiiplo in the model of Sly's shadow: a second part, moved by his hand.
static void ReplaceCaneInShadow(PlacedObjectModel* self, PlacedObject* owner, s32 handBone)
{
    ModelPart* body = &self->parts[0];
    for (s32 i = 0; i < body->stripCount; i++) {
        HideCaneInShadow(&body->strips[i], body->fogTerms[0] + VERTEX_W_NOT_DRAWN);
    }

    PushBackMemoryMark();
    ModelStreamWriter writer((u8*)AllocateBackMemory(KIIPLO_STREAM_BYTES));
    writer.Byte(body->skinned);
    writer.Byte(0);         // never used
    writer.Byte(0);         // the bones are the shadow's
    writer.Byte(0);         // no morph weights
    writer.Half(1);
    WritePartHeader(&writer, body->drawGroup, body->flags);
    writer.Half(g_kiiploStripCount);
    for (s32 i = 0; i < g_kiiploStripCount; i++) {
        WriteShadowStrip(&writer, &g_kiiploStrips[i], body->strips[0].material - g_materials, handBone);
    }
    writer.Half(0);         // no outlines
    BufferedStream memory(0, NULL, 0);
    OpenBufferedMemoryStream(&memory, writer.to - writer.begin, writer.begin);
    PlacedObjectModel kiiplo;
    FillMemory(&kiiplo, 0, sizeof(kiiplo));
    ReadPlacedObjectModel(&kiiplo, &memory, owner);
    PopBackMemoryMark();

    ModelPart* parts = (ModelPart*)AllocateFrontMemory(2 * sizeof(ModelPart));
    parts[0] = self->parts[0];
    parts[1] = kiiplo.parts[0];
    ModelPartState* states = (ModelPartState*)AllocateFrontMemory(2 * sizeof(ModelPartState));
    states[0] = self->partStates[0];
    states[1] = kiiplo.partStates[0];
    self->parts = parts;
    self->partStates = states;
    self->partCount = 2;
}

// Finds the bone of the hand that holds the cane.
static s32 FindCaneHandBone(const PlacedObjectModel* model)
{
    s32 bone = 0;
    while (model->boneIds[bone] != RIGHT_HAND_ID) {
        bone++;
    }
    return bone;
}

void ReadModelOrKiiplo(PlacedObjectModel* self, BufferedStream* stream, PlacedObject* owner)
{
    u8* memoryBefore = g_frontCursor;
    s32 copiesBefore = g_packetCopyCount;
    ReadPlacedObjectModel(self, stream, owner);
    const LevelCane* cane = FindLevelCane(self);
    if (!cane) {
        if (owner->id == PLAYER_SHADOW_CASTER_ID && self->partCount > 0) {
            ReplaceCaneInShadow(self, owner, FindCaneHandBone(self));
        }
        return;
    }

    ReplacedCane replaced;
    replaced.skinned = self->parts[0].skinned;
    replaced.drawGroup = self->parts[0].drawGroup;
    replaced.flags = self->parts[0].flags;
    replaced.hasOutline = self->partCount > 1;
    if (replaced.hasOutline) {
        replaced.outlineDrawGroup = self->parts[1].drawGroup;
        replaced.outlineFlags = self->parts[1].flags;
    }

    // The level's model is the last thing in front memory: give its room back.
    g_frontCursor = memoryBefore;
    g_packetCopyCount = copiesBefore;
    if (cane->piece == CANE_PIECE_HOOK) {
        self->partCount = 0;
        self->parts = NULL;
        self->partStates = NULL;
        return;
    }

    PushBackMemoryMark();
    ModelStreamWriter writer((u8*)AllocateBackMemory(KIIPLO_STREAM_BYTES));
    WriteKiiploModel(&writer, &replaced);
    BufferedStream memory(0, NULL, 0);
    OpenBufferedMemoryStream(&memory, writer.to - writer.begin, writer.begin);
    ReadPlacedObjectModel(self, &memory, owner);
    PopBackMemoryMark();

    if (cane->frame) {
        for (s32 i = 0; i < self->partCount; i++) {
            PlaceKiiploPart(&self->parts[i], cane);
        }
    }
    // The hook is now part of the shaft's model, which reaches farther than the level's did.
    ModelPart* part = &self->parts[0];
    f32 reach = Fpu::Sqrt(part->pos.x * part->pos.x + part->pos.y * part->pos.y + part->pos.z * part->pos.z) + part->radius;
    owner->extentRadius = MaxF(owner->extentRadius, reach);
    owner->boundRadius = MaxF(owner->boundRadius, reach);
}
