// Draws the interface's controls. Read from the original, which has six functions for each: into a batch or a queue, each on
// the screen, clipped or in the world. In the world, only images, text and grids show; the other controls just draw what is
// in them.
#include "Engine/Interface.h"
#include <algorithm>

namespace Engine {
namespace UI {

static Vec2 operator+(const Vec2& a, const Vec2& b)
{
    return Vec2(a.x + b.x, a.y + b.y);
}

static Rect Move(const Rect& rect, const Vec2& by)
{
    return {rect.left + by.x, rect.top + by.y, rect.right + by.x, rect.bottom + by.y};
}

// 00698f10, which also tells which one is inside the other. Touching is enough.
static bool Overlap(const Rect& a, const Rect& b)
{
    if (a.left <= b.left && a.top <= b.top && a.right >= b.right && a.bottom >= b.bottom)
        return true;
    if (a.left >= b.left && a.top >= b.top && b.right >= a.right && b.bottom >= a.bottom)
        return true;
    return b.right >= a.left && a.right >= b.left && b.bottom >= a.top && a.bottom >= b.top;
}

// f_0067d4b0: the top, left, bottom and right, each a pixel wide
static void DrawBounds(Box& edge, DrawQueue& queue, const Vec2& place, const Vec2& size)
{
    const struct { Vec2 place, size; } edges[] = {
        {place, Vec2(size.x, 1)},
        {place, Vec2(1, size.y)},
        {Vec2(place.x, place.y + size.y - 1), Vec2(size.x, 1)},
        {Vec2(place.x + size.x - 1, place.y), Vec2(1, size.y)},
    };
    for (const auto& next : edges) {
        edge.position = next.place;
        edge.size = next.size;
        edge.Draw(DrawPass(queue), Vec2(), 1);
    }
}

// 0069ac40, 0069ad50, 0069ae00, 0069afb0, 0069b1b0, 0069b100. Only 0069ac40 and 0069ae00 outline the control.
void Control::DrawChildren(const DrawPass& pass, const Vec2& point, float alpha) const
{
    const Manager& manager = Manager::Get();
    if (manager.showBounds && pass.queue && !pass.world && this != manager.boundsEdge.get())
        DrawBounds(*manager.boundsEdge, *pass.queue, Place(point), size);
    if (children.empty())
        return;
    const Vec2 place = Place(point);
    const float childAlpha = branchAlpha * alpha;
    DrawPass unclipped = pass;
    unclipped.clip = nullptr;
    for (const Control* child : children) {
        if (child->flags & (FLAG_HIDDEN | FLAG_ONLY_UNDER_MOUSE))
            continue;
        if (!pass.clip || child->flags & FLAG_NO_CLIP)
            child->Draw(unclipped, place, childAlpha);
        else if (Overlap(*pass.clip, Move(child->bounds, place)))
            child->Draw(pass, place, childAlpha);
    }
}

void Control::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    DrawChildren(pass, point, alpha);
}

// 006b79d0, 006b7b80, 006b7d30, 006b7f50, 006b8170, 006b8320
void Stack::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    const Vec2 place = Place(point), inner = start + point;
    const float childAlpha = branchAlpha * alpha;
    Vec2 next;
    for (const Control* child : children) {
        const Vec2 at = PlaceChild(*child, next);
        if (child->flags & (FLAG_HIDDEN | FLAG_ONLY_UNDER_MOUSE) || child->size.x == 0 || child->size.y == 0)
            continue;
        if (child->flags & (FLAG_OUTSIDE_X | FLAG_OUTSIDE_Y))
            child->Draw(pass, place, childAlpha);
        else if (!pass.clip || Overlap(*pass.clip, Move(Move(child->bounds, at), inner)))
            child->Draw(pass, inner + at, childAlpha);
    }
}

// 00697e90, 00698180, 00698000, 00698260. The control's own alpha is left out, and clipped boxes are always at depth 0.
void Box::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    // The least that a batch draws is just above 0.
    const float least = pass.batch ? 1.1210387714598537e-44f : 0;
    if (!pass.world && !(flags & BOX_HIDDEN) && (pass.clip || color.a > least)) {
        unsigned int number = 0;
        if (pass.queue) {
            DrawRecord* record;
            number = pass.queue->AcquireRecord(&record, 0x41);
            if (number != 0) {
                record->vertices = pass.queue->vertices;
                record->indices = pass.queue->indices;
                record->count = 2;
            }
        }
        if (pass.batch || number != 0) {
            PictureConstants& constants = pass.GetConstants().Add<PictureConstants>();
            const Vec2 place = Place(point);
            constants.width = size.x;
            constants.height = size.y;
            constants.x = place.x;
            constants.y = place.y;
            constants.color[0] = color.r;
            constants.color[1] = color.g;
            constants.color[2] = color.b;
            constants.color[3] = color.a;
            constants.alpha = alpha;
            constants.depth = pass.clip ? 0 : pass.depth;
            constants.unknown54 = pass.unknown54;
            if (pass.clip) {
                constants.clipLeft = pass.clip->left;
                constants.clipRight = pass.clip->right;
                constants.clipTop = pass.clip->top;
                constants.clipBottom = pass.clip->bottom;
            }
            const unsigned char mode = pass.clip ? 5 : 1;
            if (pass.batch) {
                pass.batch->Submit(nullptr, nullptr, 0, 0, mode);
            } else {
                pass.queue->Push(number, pass.queue->program, mode);
                pass.queue->ReleaseRecord(number);
            }
        }
    }
    DrawChildren(pass, point, alpha);
}

// 006a9520, 006a96e0, 006a95b0, 006a9770, 006a9650, 006a9810
void Image::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    picture.Draw(pass, Place(point), branchAlpha * alpha);
    DrawChildren(pass, point, alpha);
}

// 006925b0, 006927c0, 006926b0, 006928c0
void Button::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world && !(flags & BUTTON_NO_TEXTURE))
        picture.Draw(pass, Place(point), branchAlpha * alpha);
    DrawChildren(pass, point, alpha);
    if (!pass.world && flags & BUTTON_HAS_TEXT && label)
        label->Draw(pass, Place(point), branchAlpha * alpha);
}

// 006a6ed0, 006a6910
void Grid::FillConstants(const DrawPass& pass, const Vec2& point, float alpha) const
{
    const Vec2 place = Place(point);
    GridConstants& constants = pass.GetConstants().Add<GridConstants>();
    for (int i = 0; i < PARTS; ++i) {
        const Vec2 at = place + partPosition[i];
        constants.places[i] = {partSize[i].x, partSize[i].y, at.x, at.y};
        constants.textures[i] = {sizePart[i].x, sizePart[i].y, startPart[i].x, startPart[i].y};
    }
    constants.color[0] = color.r;
    constants.color[1] = color.g;
    constants.color[2] = color.b;
    constants.color[3] = color.a;
    constants.alpha = alpha * branchAlpha;
    constants.depth = pass.depth;
    constants.unknown144 = pass.world ? 1 : pass.unknown54;
    if (pass.clip) {
        constants.clipLeft = pass.clip->left;
        constants.clipRight = pass.clip->right;
        constants.clipTop = pass.clip->top;
        constants.clipBottom = pass.clip->bottom;
    }
}

// 006a50e0
unsigned int Grid::MakeRecord(DrawQueue& queue) const
{
    DrawRecord* record;
    const unsigned int number = queue.AcquireRecord(&record, 0x3a);
    if (number == 0)
        return 0;
    record->indices = queue.gridIndices;
    record->vertices = queue.gridVertices;
    record->count = 18;
    record->textureCount = 4;
    if (texture) {
        record->textures[2] = record->textures[3] = (unsigned short)texture->tiles;
        record->samplers[2] = 10;
        record->samplers[3] = 5;
    }
    return number;
}

// f_006a8190, 006a8230, 006a82b0, 006a8330, 006a8390, 006a8440
void Grid::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    const unsigned char mode = pass.world ? 2 : pass.clip ? 1 : 0;
    if (pass.batch) {
        FillConstants(pass, point, alpha);
        if (pass.world)
            pass.batch->SubmitGridInWorld(texture, mode);
        else
            pass.batch->SubmitGrid(texture, mode);
        DrawChildren(pass, point, alpha);
    } else if (const unsigned int number = MakeRecord(*pass.queue)) {
        FillConstants(pass, point, alpha);
        pass.queue->Push(number, pass.queue->gridProgram, mode);
        DrawChildren(pass, point, alpha);
        pass.queue->ReleaseRecord(number);
    }
}

// 006a3e90, 006a4080, 006a3f80, 006a4170
void GridButton::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world)
        grid.Draw(pass, Place(point), branchAlpha * alpha);
    DrawChildren(pass, point, alpha);
    if (!pass.world && flags & BUTTON_HAS_TEXT && label)
        label->Draw(pass, Place(point), branchAlpha * alpha);
}

// 006c4f40, 006c50b0, 006c5170, 006c5260: all in f_006c4f10
void WorldAnchor::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (pass.world) {
        DrawChildren(pass, point, alpha);
        return;
    }
    const Manager& manager = Manager::Get();
    if (manager.hideWorldAnchors || flags & FLAG_ONLY_UNDER_MOUSE)
        return;
    const bool perspective = manager.GetWorldCamera().mode == WorldCamera::PERSPECTIVE;
    DrawPass inner = pass;
    inner.depth = perspective ? depth : 0;
    if (flags & WORLD_ANCHOR_SCALES && !pass.clip)
        inner.world = &place;
    else
        inner.unknown54 = perspective ? distance : 1;
    if (pass.queue) {
        if (pass.queue->world)
            inner.queue = pass.queue->world;
        DrawChildren(inner, point, alpha);
        return;
    }
    const int owner = pass.batch->owner;
    pass.batch->owner = 0;
    DrawChildren(inner, point, alpha);
    pass.batch->owner = owner;
}

// f_006aa900, f_006aaab0, 006aaa20, 006aabf0
void Line::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (pass.world) {
        DrawChildren(pass, point, alpha);
        return;
    }
    unsigned int number = 0;
    if (pass.queue) {
        DrawRecord* record;
        number = pass.queue->AcquireRecord(&record, 0x50);
        if (number == 0)
            return;
        record->line = corners;
        record->indices = pass.queue->indices;
        record->count = 2;
    }
    LineConstants& constants = pass.GetConstants().Add<LineConstants>();
    const Vec2 place = Place(point);
    constants.color[0] = color.r;
    constants.color[1] = color.g;
    constants.color[2] = color.b;
    constants.color[3] = color.a;
    constants.x = place.x;
    constants.y = place.y;
    constants.alpha = alpha;
    if (pass.clip) {
        constants.clipLeft = pass.clip->left;
        constants.clipRight = pass.clip->right;
        constants.clipTop = pass.clip->top;
        constants.clipBottom = pass.clip->bottom;
    }
    const unsigned char mode = pass.clip ? 1 : 0;
    if (pass.batch) {
        pass.batch->SubmitLine(corners, start, end, width, mode);
    } else {
        pass.queue->Push(number, pass.queue->lineProgram, mode);
        pass.queue->ReleaseRecord(number);
    }
}

// 00690c10, 00690dc0, 00690ce0, 00690e90
void Bar::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world) {
        if (flags & BAR_HAS_BACKGROUND)
            background.Draw(pass, Place(point), branchAlpha * alpha);
        foreground.Draw(pass, Place(point), branchAlpha * alpha);
    }
    DrawChildren(pass, point, alpha);
}

// 006c26f0, 006c2950, 006c2820, 006c2a80
void TextureBar::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world) {
        if (flags & TEXTURE_BAR_HAS_SHADOW)
            shadow.Draw(pass, Place(point) + shadowOffset, branchAlpha * alpha);
        picture.Draw(pass, Place(point) + pictureOffset, branchAlpha * alpha);
    }
    DrawChildren(pass, point, alpha);
}

// 00697330, 006b9210, 006b9170, 006973c0
void TextButton::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world)
        text.Draw(pass, Place(point), branchAlpha * alpha);
    DrawChildren(pass, point, alpha);
}

// The same four
void BoxButton::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world)
        box.Draw(pass, Place(point), branchAlpha * alpha);
    DrawChildren(pass, point, alpha);
}

// 00696060, 00696270, 00696160, 00696370
void CheckBox::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world) {
        const Vec2 place = Place(point);
        const float partAlpha = branchAlpha * alpha;
        button.Draw(pass, place, partAlpha);
        if (flags & CHECK_BOX_CHECKED)
            check.Draw(pass, place + checkOffset, partAlpha);
        text.Draw(pass, place, partAlpha);
    }
    DrawChildren(pass, point, alpha);
}

// 006a1620, 006a19f0, 006a17d0, 006a1ba0. The text never leaves the box, and without a clip the other parts don't either.
void EditBox::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world) {
        const Vec2 place = Place(point);
        const float partAlpha = branchAlpha * alpha;
        Rect area = {place.x, place.y, place.x + size.x, place.y + size.y};
        DrawPass parts = pass;
        if (!pass.clip)
            parts.clip = &area;
        if (flags & EDIT_SHOWS_HIGHLIGHT)
            highlight.Draw(parts, place, partAlpha);
        if (flags & EDIT_SHOWS_CURSOR)
            cursor.Draw(parts, place, partAlpha);
        if (pass.clip) {
            area.left = std::max(area.left, pass.clip->left);
            area.top = std::max(area.top, pass.clip->top);
            area.right = std::min(area.right, pass.clip->right);
            area.bottom = std::min(area.bottom, pass.clip->bottom);
            parts.clip = &area;
        }
        text.Draw(parts, place, partAlpha);
    }
    DrawChildren(pass, point, alpha);
}

// 0068d270, 0068d3b0, 0068d310, 0068d450
void AlphaAnimation::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world && picture)
        picture->Draw(pass, Place(point), branchAlpha * alpha);
    DrawChildren(pass, point, alpha);
}

// 006b53f0, 006b55e0, 006b54e0, 006b56d0
void Slider::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world) {
        track.Draw(pass, Place(point), branchAlpha * alpha);
        shuttle.Draw(pass, Place(point), branchAlpha * alpha);
    }
    DrawChildren(pass, point, alpha);
}

// f_006ae180, f_006ae530, f_006ae370, f_006ae720. In the world it is drawn as a plain control.
void PullDown::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (pass.world) {
        DrawChildren(pass, point, alpha);
        return;
    }
    const bool open = flags & PULL_DOWN_OPEN;
    const float childAlpha = branchAlpha * alpha;
    DrawPass inside = pass;
    Vec2 place = Place(point), base = point;
    if (open) {
        // Clipped, the original adds both places.
        if (pass.clip) {
            place = place + m_keptPoint;
        } else {
            place = Place(m_keptPoint);
            base = m_keptPoint;
        }
        inside.unknown54 = m_keptUnknown54;
        inside.depth = m_keptDepth;
    } else {
        // Without a clip, the original passes on the value from the time before.
        if (!pass.clip)
            inside.unknown54 = m_keptUnknown54;
        m_keptPoint = point;
        m_keptUnknown54 = pass.unknown54;
        m_keptDepth = pass.depth;
    }
    if (pass.clip) {
        m_keptClip = *pass.clip;
        m_hasClip = true;
    }
    DrawPass unclipped = inside;
    unclipped.clip = nullptr;
    if (open)
        grid.Draw(unclipped, place, childAlpha);
    DrawPass buttonPass = inside;
    if (!pass.clip && open && m_hasClip)
        buttonPass.clip = &m_keptClip;
    if (button)
        button->Draw(buttonPass, place, childAlpha);
    DrawChildren(inside, base, alpha);
}

// 006b2780, 006b2a60, 006b2d40, 006b30c0. In the world it is drawn as a plain control.
void ScrollPanel::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (pass.world) {
        DrawChildren(pass, point, alpha);
        return;
    }
    const Vec2 place = Place(point);
    const float childAlpha = branchAlpha * alpha;
    const auto drawParts = [&] {
        if (flags & PANEL_BAR_HIDDEN)
            return;
        DrawPass parts = pass;
        parts.clip = nullptr;
        parts.unknown54 = 1;
        parts.depth = 0;
        for (const Control* part : {(const Control*)upButton.get(), (const Control*)downButton.get(), (const Control*)scrollBar.get()}) {
            if (part)
                part->Draw(parts, place, childAlpha);
        }
    };

    // Without FullClip, only the way it scrolls is clipped.
    Rect area = {place.x, place.y, size.x + place.x, size.y + place.y};
    if (pass.clip) {
        area = {std::max(pass.clip->left, area.left), std::max(pass.clip->top, area.top), std::min(pass.clip->right, area.right),
            std::min(pass.clip->bottom, area.bottom)};
        drawParts();
    }
    if (!(flags & PANEL_FULL_CLIP)) {
        if (flags & PANEL_VERTICAL) {
            area.left = 0;
            area.right = (float)Manager::Get().GetWidth();
        } else {
            area.top = 0;
            area.bottom = (float)Manager::Get().GetHeight();
        }
    }
    DrawPass inside = pass;
    inside.clip = &area;
    const Vec2 inner = Place(point + scroll);
    for (const Control* child : children) {
        if (child->flags & (FLAG_HIDDEN | FLAG_ONLY_UNDER_MOUSE))
            continue;
        if (child->flags & (FLAG_OUTSIDE_X | FLAG_OUTSIDE_Y))
            child->Draw(pass, place, childAlpha);
        else
            child->Draw(inside, inner, childAlpha);
    }
    if (!pass.clip)
        drawParts();
}

// 0068cc10, 0068cd40, 0068cca0, 0068cf60
void ScrollAnimation::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world)
        picture.Draw(pass, Place(point), branchAlpha * alpha);
    DrawChildren(pass, point, alpha);
}

// f_0068cc10, f_0068cd40, 0068cca0, 0068cf60
void FlipAnimation::Draw(const DrawPass& pass, const Vec2& point, float alpha) const
{
    if (!pass.world)
        picture.Draw(pass, Place(point), branchAlpha * alpha);
    DrawChildren(pass, point, alpha);
}

}
}
