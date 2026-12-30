/**
 * @file test/generic.c
 *
 * @brief Test: topology library
 *
 * SPDX-FileCopyrightText: 2008-2026 HPCS Group <rootsim@googlegroups.com>
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include <stdlib.h>
#include <test.h>
#include <ROOT-Sim/topology.h>

const enum topology_geometry LAST_TOPOLOGY_WITH_TWO_PARAMETERS = TOPOLOGY_TORUS;
const enum topology_geometry LAST_TOPOLOGY_VALID_VALUE = TOPOLOGY_GRAPH;
const enum topology_direction LAST_DIRECTION_VALID_VALUE = DIRECTION_SE;

// from random.c
struct topology_default_rng {
	uint64_t state[4];
};
extern struct topology_default_rng *topology_rng_create(void);


static int test_init_fini(_unused void *_)
{
	struct topology *topology;
	unsigned par1, par2; // Testing a variadic function, these are the two parameters

	for(enum topology_geometry i = 1; i <= LAST_TOPOLOGY_WITH_TWO_PARAMETERS; i++) {
		test_assert(InitializeTopology(i, 0, 0) == NULL);
		test_assert(InitializeTopology(i, 1, 0) == NULL);
		test_assert(InitializeTopology(i, 0, 1) == NULL);

		par1 = test_random_range(100) + 1;
		par2 = test_random_range(100) + 1;
		topology = InitializeTopology(i, par1, par2);
		test_assert(CountRegions(topology) == par1 * par2);
		test_assert(GetReceiver(topology, par1 * par2 + 1, DIRECTION_E) == INVALID_DIRECTION);
		test_assert(AddTopologyLink(topology, par1, par2, test_random_double()) == false);
		ReleaseTopology(topology);
	}

	for(enum topology_geometry i = LAST_TOPOLOGY_WITH_TWO_PARAMETERS + 1; i <= LAST_TOPOLOGY_VALID_VALUE; i++) {
		test_assert(InitializeTopology(i, 0) == NULL);

		par1 = test_random_range(100) + 1;
		topology = InitializeTopology(i, par1);
		test_assert(CountRegions(topology) == par1);
		test_assert(GetReceiver(topology, par1 + 1, DIRECTION_E) == INVALID_DIRECTION);
		ReleaseTopology(topology);
	}

	// Test if the variadic function detects a wrong number of parameters
	test_assert(InitializeTopology(TOPOLOGY_HEXAGON, 1) == NULL);
	test_assert(InitializeTopology(TOPOLOGY_HEXAGON, 1, 1, 1) == NULL);
	test_assert(InitializeTopology(TOPOLOGY_HEXAGON, 1, 1, 1, 1) == NULL);
	test_assert(InitializeTopology(TOPOLOGY_GRAPH, 1, 1) == NULL);
	test_assert(InitializeTopology(TOPOLOGY_GRAPH, 1, 1, 1) == NULL);
	test_assert(InitializeTopology(TOPOLOGY_GRAPH, 1, 1, 1, 1) == NULL);

	// Test what happens if wrong geometry is passed to InitializeTopology()
	test_assert(InitializeTopology(10 * TOPOLOGY_GRAPH, 1) == NULL);

	return 0;
}

static int test_torus_nd(_unused void *_)
{
	test_assert(InitializeTopology(TOPOLOGY_TORUS_ND, 0) == NULL);
	test_assert(InitializeTopology(TOPOLOGY_TORUS_ND, 2, 0, 4) == NULL);
	test_assert(InitializeTopology(TOPOLOGY_TORUS_ND, 2, 4, 0) == NULL);

	// 3D torus 4 x 4 x 4 (64 regions)
	struct topology *t3 = InitializeTopology(TOPOLOGY_TORUS_ND, 3, 4, 4, 4);
	test_assert(t3 != NULL);
	test_assert(CountRegions(t3) == 64);
	test_assert(GetNumDimensions(t3) == 3);
	test_assert(GetDimensionSize(t3, 0) == 4);
	test_assert(GetDimensionSize(t3, 1) == 4);
	test_assert(GetDimensionSize(t3, 2) == 4);
	test_assert(CountDirections(t3, 0) == 6);

	for(lp_id_t i = 0; i < 64; i++) {
		unsigned int coords[3];
		GetCoordinatesND(t3, i, coords);
		test_assert(coords[0] < 4 && coords[1] < 4 && coords[2] < 4);
		lp_id_t roundtrip = GetIdFromCoordinatesND(t3, coords);
		test_assert(roundtrip == i);

		lp_id_t recvs[6];
		GetAllReceivers(t3, i, recvs);
		for(unsigned int d = 0; d < 6; d++) {
			test_assert(recvs[d] < 64);
			test_assert(IsNeighbor(t3, i, recvs[d]));
		}
	}

	// 2D torus via TOPOLOGY_TORUS_ND should match TOPOLOGY_TORUS
	struct topology *t2_nd = InitializeTopology(TOPOLOGY_TORUS_ND, 2, 5, 5);
	struct topology *t2_std = InitializeTopology(TOPOLOGY_TORUS, 5, 5);
	test_assert(t2_nd != NULL && t2_std != NULL);
	test_assert(CountRegions(t2_nd) == CountRegions(t2_std));

	for(lp_id_t i = 0; i < 25; i++) {
		test_assert(CountDirections(t2_nd, i) == CountDirections(t2_std, i));
	}

	ReleaseTopology(t3);
	ReleaseTopology(t2_nd);
	ReleaseTopology(t2_std);

	return 0;
}

int test_rng_is_initialized(_unused void *_)
{
	struct topology_default_rng *rng = topology_rng_create();
	test_assert(rng != NULL);
	test_assert(rng->state[0] != 0);
	test_assert(rng->state[1] != 0);
	test_assert(rng->state[2] != 0);
	test_assert(rng->state[3] != 0);
	free(rng);

	return 0;
}

int main(void)
{
	test("RNG is initialized", test_rng_is_initialized, NULL);
	test("Topology initialization and release", test_init_fini, NULL);
	test("N-Dimensional Torus topology", test_torus_nd, NULL);
}
