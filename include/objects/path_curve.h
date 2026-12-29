// SPDX-License-Identifier: CC0-1.0
// Path curves: a list of keyed points in the level that things follow or are placed along (rails,
// climbables, sneak curves, paths, camera curves). A curve is sampled by time or by arc length. There are
// two kinds, made by CreatePathCurve and read from the level stream by their read method: the polyline,
// which is the base, and the spline, which keeps tangents at its keys as well.
#ifndef PATH_CURVE_H
#define PATH_CURVE_H

#include "common.h"
#include "objects/placed_object.h"   // Vec4

struct Vec4;
struct PathCurve;
struct BufferedStream;
struct Mat4A;
struct Camera;
struct GsColor;
struct VectorConstraint;   // collider.h

// The kinds CreatePathCurve makes, as the level stream numbers them.
enum PathCurveKind {
    PATH_CURVE_KIND_NONE = -1,      // in the stream: no curve
    PATH_CURVE_KIND_POLYLINE = 0,   // PathCurve: straight segments between the keys
    PATH_CURVE_KIND_SPLINE = 1,     // SplinePathCurve: Hermite segments with in and out tangents
};

// The points SampleSplineSegment samples one spline segment at.
#define SPLINE_SEGMENT_SAMPLE_COUNT 20

// The types of the methods. `at` is a time or an arc length, by the method.
typedef void (*PathCurveFn)(PathCurve* self);
typedef void (*PathCurveReadFn)(PathCurve* self, BufferedStream* stream);
typedef void (*PathCurveSampleFn)(PathCurve* self, f32 at, Vec4* outPos, Vec4* outDir);
typedef void (*PathCurveDrawFn)(PathCurve* self, s32 idx, Mat4A* matrix, Camera* camera, GsColor color,
                                s32 depthTest);
typedef void (*PathCurveTransformFn)(PathCurve* self, Mat4A* from, Mat4A* to);
typedef f32 (*PathCurveConvertFn)(PathCurve* self, f32 at);
typedef f32 (*PathCurveEndFn)(PathCurve* self);
typedef void (*PathCurveNearestFn)(PathCurve* self, Vec4* pos, VectorConstraint* anchor, Vec4* outPos,
                                   Vec4* outDir, f32* outTime, f32* outLength);
typedef void (*PathCurveNearestNearFn)(PathCurve* self, Vec4* pos, f32 at, VectorConstraint* anchor,
                                       Vec4* outPos, Vec4* outDir, f32* outTime, f32* outLength);

// The method table. The findNearest methods find the point of the curve nearest pos, the difference from
// pos constrained by anchor when there is one, and write its position, direction, time and arc length, each
// optional. findNearestPoint looks along the whole curve, the other two outward from a time or an arc length.
struct PathCurveVt {
    PathCurveReadFn read;
    PathCurveSampleFn sampleAtTime;
    PathCurveSampleFn sampleAtLength;
    PathCurveDrawFn drawSegment;                // the spline always tests depth
    PathCurveTransformFn transformPoints;
    PathCurveConvertFn lengthAtTime;
    PathCurveConvertFn timeAtLength;
    PathCurveEndFn endTime;
    PathCurveEndFn endLength;
    PathCurveFn fillLengths;                    // called once the keys are read
    PathCurveNearestFn findNearestPoint;
    PathCurveNearestNearFn findNearestNearTime;
    PathCurveNearestNearFn findNearestNearLength;
    void* reserved;                             // unused
};

// The polyline, and the base of the spline.
struct PathCurve {
    const PathCurveVt* vt;
    s32 kind;               // a PathCurveKind
    s32 wrap;               // set, the curve is closed: times and lengths past an end wrap round
    s32 count;              // the number of keys
    f32* times;             // each key's time, ascending
    f32* lengths;           // the arc length at each key
    Vec4* points;
};

// Calls of the reading, sampling and searching methods. When the curve's kind lacks the method the call does nothing
// and leaves the outputs alone. These are macros: give a plain variable or field as curve, which is evaluated up to
// three times.
#define READ_CURVE(curve, stream) ((curve)->vt->read ? (curve)->vt->read((curve), (stream)) : (void)0)
#define SAMPLE_CURVE_AT_TIME(curve, time, outPos, outDir) \
    ((curve)->vt->sampleAtTime ? (curve)->vt->sampleAtTime((curve), (time), (outPos), (outDir)) : (void)0)
#define SAMPLE_CURVE_AT_LENGTH(curve, length, outPos, outDir) \
    ((curve)->vt->sampleAtLength ? (curve)->vt->sampleAtLength((curve), (length), (outPos), (outDir)) : (void)0)
#define FIND_NEAREST_CURVE_POINT(curve, pos, anchor, outPos, outDir, outTime, outLength) \
    ((curve)->vt->findNearestPoint \
     ? (curve)->vt->findNearestPoint((curve), (pos), (anchor), (outPos), (outDir), (outTime), (outLength)) \
     : (void)0)
#define FIND_NEAREST_CURVE_POINT_NEAR_TIME(curve, pos, time, anchor, outPos, outDir, outTime, outLength) \
    ((curve)->vt->findNearestNearTime \
     ? (curve)->vt->findNearestNearTime((curve), (pos), (time), (anchor), (outPos), (outDir), (outTime), (outLength)) \
     : (void)0)
#define FIND_NEAREST_CURVE_POINT_NEAR_LENGTH(curve, pos, length, anchor, outPos, outDir, outTime, outLength) \
    ((curve)->vt->findNearestNearLength \
     ? (curve)->vt->findNearestNearLength((curve), (pos), (length), (anchor), (outPos), (outDir), (outTime), (outLength)) \
     : (void)0)

// The spline. Finding a time by arc length samples the segment concerned, and the samples of the last one
// are kept.
struct SplinePathCurve : PathCurve {
    Vec4* inTan;            // each key's tangent on arriving
    Vec4* outTan;           // and on leaving
    Vec4 samples[SPLINE_SEGMENT_SAMPLE_COUNT];
    f32 sampleLengths[SPLINE_SEGMENT_SAMPLE_COUNT]; // the running length at each sample
    s32 sampledSegment;     // the segment the samples are of, or -1
};

typedef char check_PathCurve[sizeof(PathCurve) == 0x1C ? 1 : -1];
typedef char check_SplinePathCurve[sizeof(SplinePathCurve) == 0x1D0 ? 1 : -1];

f32 MeasurePolylineLength(s32 count, Vec4* points, f32* lengths);
f32 WrapCurveKey(s32 count, f32* keys, s32 wrap, f32 key);
s32 FindPathCurveSegment(f32 key, s32 count, f32* keys, s32 wrap, f32* outOffset, f32* outSpan);
void InterpolatePolyline(f32 key, s32 count, Vec4* points, f32* keys, s32 wrap, Vec4* outPos, Vec4* outDir);
void FindNearestPolylineSegment(Vec4* pos, VectorConstraint* anchor, s32 count, Vec4* points, Vec4* outPoint,
                                Vec4* outDir, s32* outSegment, f32* outFraction);
void WalkToNearestPolylineSegment(Vec4* pos, VectorConstraint* anchor, s32 count, Vec4* points, s32 start, s32 wrap,
                                  Vec4* outPoint, Vec4* outDir, s32* outSegment, f32* outFraction);
void TransformPointsBetweenFrames(s32 count, Vec4* points, Mat4A* from, Mat4A* to);
PathCurve* CreatePathCurve(s32 kind);
f32 GetBaseCurveLengthAtTime(PathCurve* self, f32 time);
f32 GetBaseCurveTimeAtLength(PathCurve* self, f32 length);
s32 FindPathCurveSegmentByTime(PathCurve* self, f32 time, f32* offset, f32* duration);
s32 FindPathCurveSegmentByLength(PathCurve* self, f32 length, f32* offset, f32* span);
f32 MeasurePathCurveDistanceToPoint(void* context, f32 time);
f32 GetPathCurveEndTime(PathCurve* self);
f32 GetPathCurveEndLength(PathCurve* self);
f32 MeasurePathCurveDistanceToSegment(void* context, f32 time);
void FindPathCurvePointNearestSegment(PathCurve* self, Vec4* segStart, Vec4* segEnd, Vec4* outPos, Vec4* outDir,
                                      f32* outTime, f32* outLength, f32 startTime);
f32 GetPathCurveSearchStep(PathCurve* self);
void ReadPolyline(PathCurve* self, BufferedStream* src);
void SamplePolylineAtTime(PathCurve* self, f32 time, Vec4* outPos, Vec4* outDir);
void SamplePolylineAtLength(PathCurve* self, f32 length, Vec4* outPos, Vec4* outDir);
void DrawPolylineSegment(PathCurve* self, s32 idx, Mat4A* matrix, Camera* camera, GsColor color, s32 depthTest);
void TransformPolylinePoints(PathCurve* self, Mat4A* from, Mat4A* to);
f32 GetPolylineLengthAtTime(PathCurve* self, f32 time);
f32 GetPolylineTimeAtLength(PathCurve* self, f32 length);
void FillPolylineLengths(PathCurve* self);
void FindPolylineNearestPoint(PathCurve* self, Vec4* pos, VectorConstraint* anchor, Vec4* outPos, Vec4* outDir,
                              f32* outTime, f32* outLength);
void FindPolylineNearestPointNearTime(PathCurve* self, Vec4* pos, f32 time, VectorConstraint* anchor, Vec4* outPos,
                                      Vec4* outDir, f32* outTime, f32* outLength);
void FindPolylineNearestPointNearLength(PathCurve* self, Vec4* pos, f32 length, VectorConstraint* anchor, Vec4* outPos,
                                        Vec4* outDir, f32* outTime, f32* outLength);
void ReadSpline(SplinePathCurve* self, BufferedStream* src);
void ResetSplineSegmentCache(SplinePathCurve* self);
void SampleSplineSegment(SplinePathCurve* self, s32 segment);
void SampleSplineAtTime(SplinePathCurve* self, f32 time, Vec4* pos, Vec4* dir);
void SampleSplineAtLength(SplinePathCurve* self, f32 length, Vec4* pos, Vec4* dir);
void DrawSplineSegment(SplinePathCurve* self, s32 idx, Mat4A* matrix, Camera* camera, GsColor color, s32 depthTest);
void TransformSplinePoints(SplinePathCurve* self, Mat4A* from, Mat4A* to);
f32 GetSplineLengthAtTime(SplinePathCurve* self, f32 time);
f32 GetSplineTimeAtLength(SplinePathCurve* self, f32 length);
void FillSplineLengths(SplinePathCurve* self);
void FindSplineNearestPoint(SplinePathCurve* self, Vec4* pos, VectorConstraint* anchor, Vec4* outPos, Vec4* outDir,
                            f32* outTime, f32* outLength);
void FindSplineNearestPointNearTime(SplinePathCurve* self, Vec4* pos, f32 startTime, VectorConstraint* anchor,
                                    Vec4* outPos, Vec4* outDir, f32* outTime, f32* outLength);
void FindSplineNearestPointNearLength(SplinePathCurve* self, Vec4* pos, f32 length, VectorConstraint* anchor,
                                      Vec4* outPos, Vec4* outDir, f32* outTime, f32* outLength);

#endif
