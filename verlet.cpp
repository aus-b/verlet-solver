#include <Kokkos_Core.hpp>
#include <iostream>


void integrate(Kokkos::View<float*[2]> cur_pos, 
	       Kokkos::View<float*[2]> old_pos, 
	       int N) {

	const float dt = 1.0f / 60.0f;
	const float gravity = -9.81f;

	Kokkos::parallel_for("integrate", N, KOKKOS_LAMBDA(const int i) {
	float cx = cur_pos(i, 0);
	float cy = cur_pos(i, 1);
	float ox = old_pos(i,0);
	float oy = old_pos(i, 1);

	float nx = cx * 2.0f - ox;
	float ny = cy * 2.0f - oy + gravity * (dt * dt);

	old_pos(i, 0) = cx;
	old_pos(i, 1) = cy;

	cur_pos(i, 0) = nx;
	cur_pos(i, 1) = ny;

	});
}

int main(int argc, char* argv[]) {
	
	Kokkos::ScopeGuard kokkos(argc, argv);
	int N = 1;

	Kokkos::View<float*[2]> cur_pos("current_positions", N);
	Kokkos::View<float*[2]> old_pos("old_positions", N);

	Kokkos::parallel_for("init_particles", N, KOKKOS_LAMBDA(const int i) {
		cur_pos(i, 0) = 400.0f;
		cur_pos(i, 1) = 300.0f;
		old_pos(i, 0) = 400.0f;
		old_pos(i, 1) = 300.0f;
	});

	Kokkos::fence();

	auto h_cur_pos = Kokkos::create_mirror_view(cur_pos);

	for (int frame = 0; frame < 100; frame++){

        	integrate(cur_pos, old_pos, N);

        	Kokkos::fence(); 

        	Kokkos::deep_copy(h_cur_pos, cur_pos);

        	std::cout << "Frame " << frame << " | Y: " << h_cur_pos(0, 1) << std::endl;
    }

	std::cout << "\nSuccess\n";

	return 0;

}
