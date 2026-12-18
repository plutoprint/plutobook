/*
 * Copyright (c) 2022-2026 Samuel Ugochukwu <sammycageagle@gmail.com>
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#include "geometry.h"

#include <cfloat>
#include <cmath>
#include <utility>

namespace plutobook {

const Rect Rect::Empty(0, 0, 0, 0);
const Rect Rect::Invalid(0, 0, -1, -1);
const Rect Rect::Infinite(-FLT_MAX / 2.f, -FLT_MAX / 2.f, FLT_MAX, FLT_MAX);

const Transform Transform::Identity(1, 0, 0, 1, 0, 0);

Transform::Transform(float a, float b, float c, float d, float e, float f)
    : plutogfx_matrix_t{a, b, c, d, e, f}
{
}

Transform Transform::inverted() const
{
    Transform inverse;
    plutogfx_matrix_invert(this, &inverse);
    return inverse;
}

Transform Transform::operator*(const Transform& transform) const
{
    Transform result;
    plutogfx_matrix_multiply(&result, &transform, this);
    return result;
}

Transform& Transform::operator*=(const Transform& transform)
{
    return multiply(transform);
}

Transform& Transform::multiply(const Transform& transform)
{
    plutogfx_matrix_multiply(this, &transform, this);
    return *this;
}

Transform& Transform::rotate(float angle)
{
    plutogfx_matrix_rotate(this, deg2rad(angle));
    return *this;
}

Transform& Transform::rotate(float angle, float cx, float cy)
{
    return multiply(makeRotate(angle, cx, cy));
}

Transform& Transform::scale(float sx, float sy)
{
    plutogfx_matrix_scale(this, sx, sy);
    return *this;
}

Transform& Transform::shear(float shx, float shy)
{
    plutogfx_matrix_shear(this, deg2rad(shx), deg2rad(shy));
    return *this;
}

Transform& Transform::translate(float tx, float ty)
{
    plutogfx_matrix_translate(this, tx, ty);
    return *this;
}

Transform& Transform::postMultiply(const Transform& transform)
{
    plutogfx_matrix_multiply(this, this, &transform);
    return *this;
}

Transform& Transform::postRotate(float angle)
{
    return postMultiply(makeRotate(angle));
}

Transform& Transform::postRotate(float angle, float cx, float cy)
{
    return postMultiply(makeRotate(angle, cx, cy));
}

Transform& Transform::postScale(float sx, float sy)
{
    return postMultiply(makeScale(sx, sy));
}

Transform& Transform::postShear(float shx, float shy)
{
    return postMultiply(makeShear(shx, shy));
}

Transform& Transform::postTranslate(float tx, float ty)
{
    return postMultiply(makeTranslate(tx, ty));
}

Transform& Transform::invert()
{
    plutogfx_matrix_invert(this, this);
    return *this;
}

Point Transform::mapPoint(float x, float y) const
{
    Point point;
    plutogfx_matrix_map(this, x, y, &point.x, &point.y);
    return point;
}

Point Transform::mapPoint(const Point& point) const
{
    Point result;
    plutogfx_matrix_map_point(this, &point, &result);
    return result;
}

Rect Transform::mapRect(const Rect& rect) const
{
    if(!rect.isValid()) {
        return Rect::Invalid;
    }

    Rect result;
    plutogfx_matrix_map_rect(this, &rect, &result);
    return result;
}

float Transform::xScale() const
{
    return std::sqrt(a * a + c * c);
}

float Transform::yScale() const
{
    return std::sqrt(b * b + d * d);
}

bool Transform::parse(const char* data, size_t length)
{
    return plutogfx_matrix_parse(this, data, length);
}

bool Transform::isInvertible() const
{
    return std::isnormal(determinant());
}

Transform Transform::makeRotate(float angle)
{
    Transform transform;
    plutogfx_matrix_init_rotate(&transform, deg2rad(angle));
    return transform;
}

Transform Transform::makeRotate(float angle, float cx, float cy)
{
    Transform transform;
    plutogfx_matrix_init_translate(&transform, cx, cy);
    plutogfx_matrix_rotate(&transform, deg2rad(angle));
    plutogfx_matrix_translate(&transform, -cx, -cy);
    return transform;
}

Transform Transform::makeScale(float sx, float sy)
{
    Transform transform;
    plutogfx_matrix_init_scale(&transform, sx, sy);
    return transform;
}

Transform Transform::makeShear(float shx, float shy)
{
    Transform transform;
    plutogfx_matrix_init_shear(&transform, deg2rad(shx), deg2rad(shy));
    return transform;
}

Transform Transform::makeTranslate(float tx, float ty)
{
    Transform transform;
    plutogfx_matrix_init_translate(&transform, tx, ty);
    return transform;
}

Path::Path()
    : m_path(plutogfx_path_create())
{
}

Path::Path(const Path& path)
    : m_path(plutogfx_path_reference(path.m_path))
{
}

Path::Path(Path&& path)
    : m_path(std::exchange(path.m_path, plutogfx_path_create()))
{
}

Path::~Path()
{
    plutogfx_path_destroy(m_path);
}

Path& Path::operator=(const Path& path)
{
    plutogfx_path_reference(path.m_path);
    plutogfx_path_destroy(m_path);
    m_path = path.m_path;
    return *this;
}

Path Path::transformed(const Transform& transform) const
{
    return Path(plutogfx_path_clone(m_path, &transform));
}

Path& Path::operator=(Path&& path)
{
    std::swap(m_path, path.m_path);
    return *this;
}

plutogfx_path_t* Path::detach()
{
    if(plutogfx_path_get_reference_count(m_path) > 1) {
        auto path = plutogfx_path_clone(m_path, nullptr);
        plutogfx_path_destroy(m_path);
        m_path = path;
    }

    return m_path;
}

void Path::moveTo(float x1, float y1)
{
    plutogfx_path_move_to(detach(), x1, y1);
}

void Path::lineTo(float x1, float y1)
{
    plutogfx_path_line_to(detach(), x1, y1);
}

void Path::cubicTo(float x1, float y1, float x2, float y2, float x3, float y3)
{
    plutogfx_path_cubic_to(detach(), x1, y1, x2, y2, x3, y3);
}

void Path::close()
{
    plutogfx_path_close(detach());
}

void Path::addEllipse(float cx, float cy, float rx, float ry)
{
    plutogfx_path_add_ellipse(detach(), cx, cy, rx, ry);
}

void Path::addRoundedRect(const RoundedRect& rrect)
{
    addRoundedRect(rrect.rect(), rrect.radii());
}

void Path::addRoundedRect(const Rect& rect, const RectRadii& radii)
{
    if(radii.isZero()) {
        addRect(rect);
        return;
    }

    constexpr auto ccp = 0.447715f;

    auto x1 = rect.x;
    auto x2 = rect.x + rect.w;
    auto y1 = rect.y;
    auto y2 = rect.y + rect.h;

    plutogfx_path_reserve(detach(), 28);

    moveTo(x1 + radii.tl.w, y1);
    lineTo(x2 - radii.tr.w, y1);
    if(radii.tr.w > 0 || radii.tr.h > 0) {
        cubicTo(x2 - radii.tr.w * ccp, y1, x2, y1 + radii.tr.h * ccp, x2, y1 + radii.tr.h);
    }

    lineTo(x2, y2 - radii.br.h);
    if(radii.br.w > 0 || radii.br.h > 0) {
        cubicTo(x2, y2 - radii.br.h * ccp, x2 - radii.br.w * ccp, y2, x2 - radii.br.w, y2);
    }

    lineTo(x1 + radii.bl.w, y2);
    if(radii.bl.w > 0 || radii.bl.h > 0) {
        cubicTo(x1 + radii.bl.w * ccp, y2, x1, y2 - radii.bl.h * ccp, x1, y2 - radii.bl.h);
    }

    lineTo(x1, y1 + radii.tl.h);
    if(radii.tl.w > 0 || radii.tl.h > 0) {
        cubicTo(x1, y1 + radii.tl.h * ccp, x1 + radii.tl.w * ccp, y1, x1 + radii.tl.w, y1);
    }

    close();
}

void Path::addRect(const Rect& rect)
{
    plutogfx_path_add_rect(detach(), rect.x, rect.y, rect.w, rect.h);
}

void Path::reset()
{
    plutogfx_path_reset(detach());
}

Rect Path::boundingRect() const
{
    Rect extents;
    plutogfx_path_extents(m_path, NULL, &extents, false);
    return extents;
}

bool Path::parse(const char* data, size_t length)
{
    return plutogfx_path_parse(detach(), data, length);
}

PathIterator::PathIterator(const Path& path)
{
    plutogfx_path_iterator_init(&m_iterator, path.get(), nullptr);
}

bool PathIterator::hasNext() const
{
    return plutogfx_path_iterator_has_next(&m_iterator);
}

PathCommand PathIterator::next(std::array<Point, 3>& points)
{
    plutogfx_point_t segment[3];
    auto command = plutogfx_path_iterator_next(&m_iterator, segment);
    switch(command) {
    case PLUTOGFX_PATH_COMMAND_MOVE_TO:
    case PLUTOGFX_PATH_COMMAND_LINE_TO:
    case PLUTOGFX_PATH_COMMAND_CLOSE:
        points[0] = Point(segment[0].x, segment[0].y);
        break;
    case PLUTOGFX_PATH_COMMAND_CUBIC_TO:
        points[0] = Point(segment[0].x, segment[0].y);
        points[1] = Point(segment[1].x, segment[1].y);
        points[2] = Point(segment[2].x, segment[2].y);
        break;
    }

    return static_cast<PathCommand>(command);
}

PathMeasure::PathMeasure()
    : m_measure(plutogfx_path_measure_create())
{
}

PathMeasure::~PathMeasure()
{
    plutogfx_path_measure_destroy(m_measure);
}

void PathMeasure::addPath(const Path& path)
{
    plutogfx_path_measure_add_path(m_measure, path.get(), nullptr);
}

float PathMeasure::length() const
{
    return plutogfx_path_measure_get_length(m_measure);
}

bool PathMeasure::pointAtLength(float distance, Point& point, float& angle) const
{
    if(!plutogfx_path_measure_get_point(m_measure, distance, &point, &angle))
        return false;
    angle = rad2deg(angle);
    return true;
}

void PathMeasure::reset()
{
    plutogfx_path_measure_reset(m_measure);
}

} // namespace plutobook
