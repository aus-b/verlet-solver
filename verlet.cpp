#include <Kokkos_Core.hpp>
#include <iostream>
#include <raylib.h>

void integrate(Kokkos::View<float*[2]> cur_pos, Kokkos::View<float*[2]> old_pos, int N) {
    const float dt = 1.0f / 60.0f;
    const float gravity = -200.0f;

    Kokkos::parallel_for("integrate", N, KOKKOS_LAMBDA(const int i) {
        float cx = cur_pos(i, 0);
        float cy = cur_pos(i, 1);
        float ox = old_pos(i, 0);
        float oy = old_pos(i, 1);

        float nx = cx * 2.0f - ox;
        float ny = cy * 2.0f - oy + gravity * (dt * dt);

        old_pos(i, 0) = cx;
        old_pos(i, 1) = cy;

        cur_pos(i, 0) = nx;
        cur_pos(i, 1) = ny;
    });
}

void solve_boundaries(Kokkos::View<float*[2]> cur_pos, Kokkos::View<float*[2]> old_pos, int N, float screenWidth, float screenHeight, float radius) {
    const float bounceLoss = 0.8f;

    Kokkos::parallel_for("boundaries", N, KOKKOS_LAMBDA(const int i) {
        float cx = cur_pos(i, 0);
        float cy = cur_pos(i, 1);
        float ox = old_pos(i, 0);
        float oy = old_pos(i, 1);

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
    
    int N = 20;
    int screenWidth = 800;
    int screenHeight = 600;
    float radius = 5.0f;

    float startX = 10.0f;
    float startY = 500.0f;
    float xMom = 1.0f;
    float yMom = 0.0f;

    Kokkos::View<float*[2]> cur_pos("current_positions", N);
    Kokkos::View<float*[2]> old_pos("old_positions", N);

    Kokkos::parallel_for("init_particles", N, KOKKOS_LAMBDA(const int i) {
        cur_pos(i, 0) = startX + (i * 10);
        cur_pos(i, 1) = startY + (i * 0);
        old_pos(i, 0) = startX - xMom + (i * 10);
        old_pos(i, 1) = startY - yMom + (i * 5);
    });

    Kokkos::fence();

    auto h_cur_pos = Kokkos::create_mirror_view(cur_pos);

    InitWindow(screenWidth, screenHeight, "Kokkos Verlet Engine");
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        integrate(cur_pos, old_pos, N);
        solve_boundaries(cur_pos, old_pos, N, screenWidth, screenHeight, radius);

        Kokkos::fence(); 
        Kokkos::deep_copy(h_cur_pos, cur_pos);

        BeginDrawing();
        ClearBackground(RAYWHITE);

        for (int i = 0; i < N; i++) {
            DrawCircle(h_cur_pos(i, 0), screenHeight - h_cur_pos(i, 1), radius, BLUE);
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
