// SPDX-License-Identifier: CC0-1.0
// The flashlight beam (flashlight_beam.h): the volume its light fills, which grows and shrinks, and
// whether a point is in it.
#include "common.h"
#include "vu0.h"
#include "shapes.h"
#include "flashlight_beam.h"
#include "camera.h"
#include "functions/matrix.h"
#include "functions/volume_tree.h"
#include "functions/placed_object.h"
#include "functions/math_helpers.h"
#include "functions/flashlight_beam.h"
#include "functions/game_clock.h"
#include "functions/render_frame.h"

// Sets a beam up at full size. It grows and shrinks by up to 1 a second.
void InitFlashlightBeam(FlashlightBeam* self)
{
    InitPlacedObject(self);
    self->targetScale = 1.0f;
    self->currentScale = 1.0f;
    self->scaleRamp.Set(1.0f, 0.2f, 0.1f);
}

// Loads the beam with the volume it lights.
void LoadFlashlightBeam(FlashlightBeam* self, BufferedStream* stream)
{
    LoadPlacedObject(self, stream);
    ReadVolumeTree(stream, &self->planeCount, &self->planes, &self->nodeCount, &self->nodes);
}

// Eases the beam's scale toward its target.
void UpdateFlashlightBeam(FlashlightBeam* self, f32 dt)
{
    UpdatePlacedObject(self, dt);
    self->currentScale = ApproachValueWithRamp(self->currentScale, self->targetScale, g_gameClock.dt,
                                               &self->scaleRamp, NULL);
}

// Draws the beam at its scale.
void DrawFlashlightBeam(FlashlightBeam* self, Camera* camera, FadedTransform* transform)
{
    Mat4A scale;
    BuildUniformScaleAboutPoint(NULL, &scale, self->currentScale);
    FadedTransform scaled;
    BuildPlacedObjectTransform(self, transform, &scaled);
    scaled.matrix = MultiplyMatrices(scaled.matrix, scale);
    DrawPlacedObject(self, camera, &scaled);
}

// Whether a point of the world is in the beam. Nothing is in one that has shrunk to nothing.
s32 IsPointInFlashlightBeam(FlashlightBeam* self, const Vec4* point)
{
    Vec4 localPoint;
    if (self->currentScale < 0.0001f) {
        return 0;
    }
    TransformPointBetweenFrames(NULL, self, point, &localPoint);
    Vu0::Q(localPoint) = Vu0::MulX(Vu0::Q(localPoint), Vu0::Scalar(1.0f / self->currentScale));
    return IsPointInsideFaceTree(self->nodes, &localPoint);
}
