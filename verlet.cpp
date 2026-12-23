#include <Kokkos_Core.hpp>
#include <iostream>
#include <raylib.h>
#include <stdio.h>
#include <utility>

#define RAYGUI_IMPLEMENTATION
#include "raygui.h"


KOKKOS_INLINE_FUNCTION
int to_grid(float x, float y, float cell_size, int columns, int rows) {
    int gx = x / cell_size;
    int gy = y / cell_size;

    gx = Kokkos::clamp(gx, 0, columns - 1);
    gy = Kokkos::clamp(gy, 0, rows - 1);

    return gx + gy * columns;
}

KOKKOS_INLINE_FUNCTION
void resolve_pair(float i_cx, float i_cy, float i_ox, float i_oy, float j_cx, float j_cy, float j_ox, float j_oy, float radius, float& dcx, float& dcy, float& dox, float& doy) {
    float dx = i_cx - j_cx;
    float dy = i_cy - j_cy;

    float dist_sq = (dx * dx) + (dy * dy);
    float min_dist = 2.0f * radius;

    if (dist_sq < (min_dist * min_dist) && dist_sq > 1e-8f) {
        float dist = Kokkos::sqrt(dist_sq);
        float nx = dx / dist;
        float ny = dy / dist;

        float rvx = (i_cx - i_ox) - (j_cx - j_ox);
        float rvy = (i_cy - i_oy) - (j_cy - j_oy);
        float v_along_normal = (rvx * nx) + (rvy * ny);

        float overlap = min_dist - dist;
        float push_x = 0.5f * overlap * nx;
        float push_y = 0.5f * overlap * ny;

        dcx += push_x;
        dcy += push_y;
        dox += push_x;
        doy += push_y;

        if (v_along_normal < 0.0f) {
            const float restitution = 0.2f;
            float impulse = 0.5f * (1.0f + restitution) * v_along_normal;
            dox += impulse * nx;
            doy += impulse * ny;
        }
    }
}

void build_grid(Kokkos::View<float*[2]> cur_pos, Kokkos::View<float*[2]> old_pos, Kokkos::View<int*> cell_offsets, Kokkos::View<float*[2]> cur_pos_sorted, Kokkos::View<float*[2]> old_pos_sorted, int cell_count, float cell_size, int columns, int rows, int N) {

    Kokkos::deep_copy(cell_offsets, 0);

    Kokkos::parallel_for("increment_offsets", N, KOKKOS_LAMBDA(const int i) {
        int cell_index = to_grid(cur_pos(i, 0), cur_pos(i, 1), cell_size, columns, rows);
        Kokkos::atomic_inc(&cell_offsets(cell_index));
    });


    Kokkos::parallel_scan("prefix_sum", cell_count, KOKKOS_LAMBDA(const int c, int& running_sum, const bool is_final) {
            running_sum += cell_offsets(c);
            if (is_final) {
                cell_offsets(c) = running_sum;
                if (c == cell_count - 1) {
                    cell_offsets(cell_count) = running_sum;
                }
            } 
        }

);
    Kokkos::parallel_for("physical_sort", N, KOKKOS_LAMBDA(const int i) {
        int cell_index = to_grid(cur_pos(i, 0), cur_pos(i, 1), cell_size, columns, rows);
        int sorted_index = Kokkos::atomic_sub_fetch(&cell_offsets(cell_index), 1);
        cur_pos_sorted(sorted_index, 0) = cur_pos(i, 0);
        cur_pos_sorted(sorted_index, 1) = cur_pos(i, 1);
        old_pos_sorted(sorted_index, 0) = old_pos(i, 0);
        old_pos_sorted(sorted_index, 1) = old_pos(i, 1);
    });
}


//Integration function for the applicaiton of physical forces upon the particles
void integrate(Kokkos::View<float*[2]> cur_pos, Kokkos::View<float*[2]> old_pos, int N, float gravity, float dt) {

    //Kernel
    Kokkos::parallel_for("integrate", N, KOKKOS_LAMBDA(const int i) {

        //Register the current and previous positions of the particles
        float cx = cur_pos(i, 0);
        float cy = cur_pos(i, 1);
        float ox = old_pos(i, 0);
        float oy = old_pos(i, 1);

        //Apply momentum and gravity
        float nx = cx * 2.0f - ox;
        float ny = cy * 2.0f - oy + gravity * (dt * dt);

        //Update arrays with newly calculated positions
        old_pos(i, 0) = cx;
        old_pos(i, 1) = cy;

        cur_pos(i, 0) = nx;
        cur_pos(i, 1) = ny;
    });
}

void naive_solve_collisions(Kokkos::View<float*[2]> cur_pos, Kokkos::View<float*[2]> old_pos, Kokkos::View<float*[2]> cur_pos_out, Kokkos::View<float*[2]> old_pos_out, int N, float radius) {

    Kokkos::parallel_for("naive_collisions", N, KOKKOS_LAMBDA(const int i) {
        float i_cx = cur_pos(i, 0);
        float i_cy = cur_pos(i, 1);
        float i_ox = old_pos(i, 0);
        float i_oy = old_pos(i, 1);

        float dcx = 0.0f, dcy = 0.0f, dox = 0.0f, doy = 0.0f;

        for (int j = 0; j < N; ++j) {
            if (i == j) continue;
            resolve_pair(i_cx, i_cy, i_ox, i_oy, cur_pos(j, 0), cur_pos(j, 1), old_pos(j, 0), old_pos(j, 1), radius, dcx, dcy, dox, doy);
        }

        cur_pos_out(i, 0) = i_cx + dcx;
        cur_pos_out(i, 1) = i_cy + dcy;
        old_pos_out(i, 0) = i_ox + dox;
        old_pos_out(i, 1) = i_oy + doy;
    });
}

void optimal_solve_collisions(Kokkos::View<float*[2]> cur_pos, Kokkos::View<float*[2]> old_pos, Kokkos::View<float*[2]> cur_pos_out, Kokkos::View<float*[2]> old_pos_out, Kokkos::View<int*> cell_offsets, int N, float radius, float cell_size, int columns, int rows) {

    Kokkos::parallel_for("optimal_collisions", N, KOKKOS_LAMBDA(const int i) {
        float i_cx = cur_pos(i, 0);
        float i_cy = cur_pos(i, 1);
        float i_ox = old_pos(i, 0);
        float i_oy = old_pos(i, 1);

        float dcx = 0.0f, dcy = 0.0f, dox = 0.0f, doy = 0.0f;

        int gx = Kokkos::clamp(static_cast<int>(i_cx / cell_size), 0, columns - 1);
        int gy = Kokkos::clamp(static_cast<int>(i_cy / cell_size), 0, rows - 1);

        for (int dy = -1; dy <= 1; ++dy) {
            int ny = gy + dy;
            if (ny < 0 || ny >= rows) continue;

            for (int dx = -1; dx <= 1; ++dx) {
                int nx = gx + dx;
                if (nx < 0 || nx >= columns) continue;

                int neighbor_cell = nx + ny * columns;
                int start = cell_offsets(neighbor_cell);
                int end = cell_offsets(neighbor_cell + 1);

                for (int j = start; j < end; ++j) {
                    if (i == j) continue;
                    resolve_pair(i_cx, i_cy, i_ox, i_oy, cur_pos(j, 0), cur_pos(j, 1), old_pos(j, 0), old_pos(j, 1), radius, dcx, dcy, dox, doy);
                }
            }
        }

        cur_pos_out(i, 0) = i_cx + dcx;
        cur_pos_out(i, 1) = i_cy + dcy;
        old_pos_out(i, 0) = i_ox + dox;
        old_pos_out(i, 1) = i_oy + doy;
    });
}

//Function for the resolution of particle colisions with the window boundaries
void solve_boundaries(Kokkos::View<float*[2]> cur_pos, Kokkos::View<float*[2]> old_pos, int N, float screenWidth, float screenHeight, float radius) {
    const float bounceLoss = 0.8f;

    //Kernel
    Kokkos::parallel_for("boundaries", N, KOKKOS_LAMBDA(const int i) {

        //Register current positions
        float cx = cur_pos(i, 0);
        float cy = cur_pos(i, 1);
        float ox = old_pos(i, 0);
        float oy = old_pos(i, 1);

        //Collison logic
        if (cx < radius) {
            cur_pos(i, 0) = radius;
            float vx = cx - ox;
            old_pos(i, 0) = cur_pos(i, 0) + (vx * bounceLoss);
        } else if (cx > screenWidth - radius) {
            cur_pos(i, 0) = screenWidth - radius;
            float vx = cx - ox;
            old_pos(i, 0) = cur_pos(i, 0) + (vx * bounceLoss);
        }

        if (cy < radius) {
            cur_pos(i, 1) = radius;
            float vy = cy - oy;
            old_pos(i, 1) = cur_pos(i, 1) + (vy * bounceLoss);
        } else if (cy > screenHeight - radius) {
            cur_pos(i, 1) = screenHeight - radius;
            float vy = cy - oy;
            old_pos(i, 1) = cur_pos(i, 1) + (vy * bounceLoss);
        }
    });
}

int main(int argc, char* argv[]) {
    Kokkos::ScopeGuard kokkos(argc, argv);
    
    int N = 10000; //Number of paricles
    int screenWidth = 1000;
    int screenHeight = 800;
    float radius = 3;

    const int substeps = 8;
    const float dt = (1.0f / 60.0f) / substeps;

    float margin = radius * 2.0f;
    float spacing = 1.0f;
    float step = (radius * 2.0f) + spacing;

    int particlesPerRow = (screenWidth - 2.0f * margin) / step;
    float startX = margin;
    float startY = screenHeight - margin;

    float xMom = 5.0f / substeps;
    float yMom = 0.0f / substeps;

    const float gravity_presets[5] = { -1000.0f, -250.0f, 0.0f, 250.0f, 1000.0f };
    int gravity_mode = 1;
    float gravity = gravity_presets[gravity_mode];

    //Uniform Grid Stuff

    float prev_radius = radius;
    float cell_size = radius * 2.0f;
    int rows = ceil(screenHeight / cell_size);
    int columns = ceil(screenWidth / cell_size);
    int cell_count = rows * columns;
    Kokkos::View<int*> cell_offsets("cell_offsets", cell_count + 1);

    int collision_mode = 0; // 1 = optimized, 0 = naive

    Kokkos::View<float*[2]> cur_pos_sorted("cur_pos_sorted", N);
    Kokkos::View<float*[2]> old_pos_sorted("old_pos_sorted", N);

    //Structure of Arrays
    Kokkos::View<float*[2]> cur_pos("current_positions", N);
    Kokkos::View<float*[2]> old_pos("old_positions", N);

    //Initialize particles
    Kokkos::parallel_for("init_particles", N, KOKKOS_LAMBDA(const int i) {
        cur_pos(i, 0) = startX + ((i % particlesPerRow) * step);
        cur_pos(i, 1) = startY - ((i / particlesPerRow) * step);
        old_pos(i, 0) = cur_pos(i, 0) - xMom;
        old_pos(i, 1) = cur_pos(i, 1) - yMom;
    });

    //Wait until all particles are initialized
    Kokkos::fence();

    //Mirror position array in CPU
    auto h_cur_pos = Kokkos::create_mirror_view(cur_pos);

    //Init Raylib
    InitWindow(screenWidth, screenHeight, "Kokkos Verlet Engine");
    SetTargetFPS(60);

    while (!WindowShouldClose()) {

        if (radius != prev_radius) {
        cell_size = radius * 2.0f;
        rows = ceil(screenHeight / cell_size);
        columns = ceil(screenWidth / cell_size);
        cell_count = rows * columns;
        Kokkos::resize(cell_offsets, cell_count + 1);
        prev_radius = radius;
        }

        //Physics
        for (int i = 0; i < substeps; i++) {
            integrate(cur_pos, old_pos, N, gravity, dt);
            solve_boundaries(cur_pos, old_pos, N, screenWidth, screenHeight, radius);

            if (collision_mode == 1) {
                naive_solve_collisions(cur_pos, old_pos, cur_pos_sorted, old_pos_sorted, N, radius);

                std::swap(cur_pos, cur_pos_sorted);
                std::swap(old_pos, old_pos_sorted);
            } else {

            build_grid(cur_pos, old_pos, cell_offsets, cur_pos_sorted, old_pos_sorted, cell_count, cell_size, columns, rows, N);

            std::swap(cur_pos, cur_pos_sorted);
            std::swap(old_pos, old_pos_sorted);

            optimal_solve_collisions(cur_pos, old_pos, cur_pos_sorted, old_pos_sorted, cell_offsets, N, radius, cell_size, columns, rows);

            std::swap(cur_pos, cur_pos_sorted);
            std::swap(old_pos, old_pos_sorted);
            }
}

        //Wait for physics
        Kokkos::fence(); 

        //Copy GPU array to CPU
        Kokkos::deep_copy(h_cur_pos, cur_pos);

        //Rendering
        BeginDrawing();
        ClearBackground(RAYWHITE);

        //Particles
        for (int i = 0; i < N; i++) {
            DrawRectangle(h_cur_pos(i, 0) - radius, screenHeight - h_cur_pos(i, 1) - radius, radius * 2, radius * 2, RED);
        }

        //GUI
        GuiLabel((Rectangle){ 15, 20, 65, 20 }, "Collisions");
        GuiToggleGroup((Rectangle){ 80, 20, 60, 20 }, "Optimized;Naive", &collision_mode);

        GuiLabel((Rectangle){ 15, 50, 65, 20 }, "Gravity");
        GuiToggleGroup((Rectangle){ 80, 50, 24, 20 }, " ; ; ; ; ", &gravity_mode);
        gravity = gravity_presets[gravity_mode];

        // GuiSliderBar((Rectangle){ 80, 80, 120, 20 }, "Radius", TextFormat("%.1f", radius),&radius, 2.0f, 10.0f);
        //

        DrawFPS(screenWidth - 75, screenHeight - 800);

        EndDrawing();
    }

    CloseWindow();
    return 0;
} 
