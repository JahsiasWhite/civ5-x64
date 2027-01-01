// A frame of the interface: what the shaders know of the cameras, then everything that is drawn, in order.
#include "Engine/Interface.h"
#include <cmath>
#include <cstring>

namespace Engine {
namespace UI {

typedef float Matrix[4][4];

static void Copy(Matrix& to, const Matrix& from) { std::memcpy(to, from, sizeof(to)); }

// f_0067c9f0: pixels, with y down and a depth from 0 to 10
static void MakeScreenMatrix(Matrix& m, int width, int height)
{
    std::memset(m, 0, sizeof(m));
    m[0][0] = 2.0f / (float)width;
    m[1][1] = -2.0f / (float)height;
    m[2][2] = -0.1f;
    m[3][0] = -1;
    m[3][1] = 1;
    m[3][3] = 1;
}

// What points to the right and up on the screen, in the world
static void FindAxes(const Matrix& view, const Matrix& projection, Vec3* right, Vec3* up)
{
    double m[4][4] = {};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            for (int k = 0; k < 4; ++k)
                m[i][j] += (double)view[i][k] * projection[k][j];
        }
    }
    // The first two rows of the inverse, by cofactors
    const auto cofactor = [&m](int row, int column) {
        double s[3][3];
        for (int i = 0, a = 0; i < 4; ++i) {
            if (i == row)
                continue;
            for (int j = 0, b = 0; j < 4; ++j) {
                if (j != column)
                    s[a][b++] = m[i][j];
            }
            ++a;
        }
        const double d = s[0][0] * (s[1][1] * s[2][2] - s[1][2] * s[2][1]) - s[0][1] * (s[1][0] * s[2][2] - s[1][2] * s[2][0])
            + s[0][2] * (s[1][0] * s[2][1] - s[1][1] * s[2][0]);
        return (row + column) % 2 ? -d : d;
    };
    double determinant = 0;
    for (int i = 0; i < 4; ++i)
        determinant += m[i][0] * cofactor(i, 0);
    if (determinant == 0)
        return;
    Vec3* const axes[] = {right, up};
    for (int i = 0; i < 2; ++i) {
        const double x = cofactor(0, i) / determinant, y = cofactor(1, i) / determinant, z = cofactor(2, i) / determinant;
        const double length = std::sqrt(x * x + y * y + z * z);
        axes[i]->x = (float)(x / length);
        axes[i]->y = (float)(y / length);
        axes[i]->z = (float)(z / length);
    }
}

// f_00682d80, f_006a56c0. Left out: the mouse's picture, the yields' icons and a screen that only a running game has.
void Manager::Draw(int target, DrawQueue& queue, InterfaceFrame* frame) const
{
    const float pixelInWorld = 0.15f;
    CameraConstants camera;
    MakeScreenMatrix(camera.screen, m_width, m_height);
    camera.pixel = pixelInWorld;
    if (!m_worldCamera.copies.empty()) {
        Copy(camera.view, m_worldCamera.copies[0].view);
        Copy(camera.projection, m_worldCamera.projection);
        FindAxes(camera.view, camera.projection, &camera.right, &camera.up);
    }
    frame->text = frame->grids = frame->pictures = camera;
    Copy(frame->lines, camera.screen);
    if (m_worldCamera.mode == WorldCamera::FLAT) {
        CameraConstants& flat = frame->pictures;
        flat.right = {1, 0, 0};
        flat.up = {0, -1, 0};
        flat.pixel = m_worldCamera.zoom * 0.6f;
        std::memset(flat.view, 0, sizeof(flat.view));
        for (int i = 0; i < 4; ++i)
            flat.view[i][i] = 1;
        Copy(flat.projection, camera.screen);
    }

    // What is in the world has a queue of its own, which goes first.
    frame->batches.clear();
    if (queue.world)
        frame->batches.push_back({queue.world, target, queue.world->entries.size(), 0});
    frame->batches.push_back({&queue, target, queue.entries.size(), 0});

    const DrawPass pass(queue);
    for (const Context* screen : m_screens) {
        if (!(screen->flags & FLAG_HIDDEN))
            screen->Draw(pass, Vec2(), 1);
    }
    if (m_shownPopup)
        m_shownPopup->Draw(pass, Vec2(), 1);
    for (const Control* modal : m_modals) {
        if (modal->flags & FLAG_MODAL)
            modal->Draw(pass, Vec2(), 1);
    }
    tips->Draw(pass, Vec2(), 1);

    for (InterfaceFrame::Batch& batch : frame->batches)
        batch.end = batch.queue->entries.size();
}

}
}
