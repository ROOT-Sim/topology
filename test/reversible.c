/**
 * @file test/reversible.c
 *
 * @brief Test: pluggable RNG and reversibility for topology library
 *
 * SPDX-FileCopyrightText: 2008-2026 HPCS Group <rootsim@googlegroups.com>
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include <test.h>
#include <ROOT-Sim/topology.h>

#include <stdint.h>
#include <stdlib.h>

/*
 * Simple reversible counter-based mock RNG.
 * Uses splitmix64 as a stateless hash of (seed + counter) so advancing and
 * rewinding by any number of steps is exact and trivial to verify.
 */
struct mock_rng_ctx {
	uint64_t seed;
	uint64_t step;
};

static uint64_t splitmix64(uint64_t x)
{
	x += UINT64_C(0x9e3779b97f4a7c15);
	x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
	x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
	return x ^ (x >> 31);
}

static double mock_random(void *ctx)
{
	struct mock_rng_ctx *m = (struct mock_rng_ctx *)ctx;
	uint64_t v = splitmix64(m->seed + m->step++);
	return (double)(v >> 11) * (1.0 / 9007199254740992.0);
}

static void mock_rewind(void *ctx, uint64_t steps)
{
	struct mock_rng_ctx *m = (struct mock_rng_ctx *)ctx;
	m->step -= steps;
}

static const struct topology_rng mock_reversible_rng = {
	.random = mock_random,
	.rewind = mock_rewind,
};

static const struct topology_rng mock_nonreversible_rng = {
	.random = mock_random,
	.rewind = NULL,
};

static int verify_geometry_reversibility(struct topology *t, lp_id_t from)
{
	enum { N_EVENTS = 64 };
	struct mock_rng_ctx ctx = { .seed = 12345 + from, .step = 100 };

	test_assert(SetTopologyRNG(t, &mock_reversible_rng, &ctx) == true);
	test_assert(IsTopologyReversible(t) == true);

	/* Single-step forward -> reverse -> forward */
	uint64_t step_before = ctx.step;
	lp_id_t r1 = GetReceiver(t, from, DIRECTION_RANDOM);
	test_assert(GetReceiverReverse(t, from, DIRECTION_RANDOM) == true);
	test_assert(ctx.step == step_before);
	lp_id_t r2 = GetReceiver(t, from, DIRECTION_RANDOM);
	test_assert(r1 == r2);
	test_assert(GetReceiverReverse(t, from, DIRECTION_RANDOM) == true);
	test_assert(ctx.step == step_before);

	/* Multi-event LIFO rollback */
	lp_id_t seq[N_EVENTS];
	for(int i = 0; i < N_EVENTS; i++)
		seq[i] = GetReceiver(t, from, DIRECTION_RANDOM);

	for(int i = N_EVENTS - 1; i >= 0; i--)
		test_assert(GetReceiverReverse(t, from, DIRECTION_RANDOM) == true);

	test_assert(ctx.step == step_before);

	for(int i = 0; i < N_EVENTS; i++)
		test_assert(GetReceiver(t, from, DIRECTION_RANDOM) == seq[i]);

	return 0;
}

static int test_default_not_reversible(_unused void *_)
{
	struct topology *t = InitializeTopology(TOPOLOGY_TORUS, 4, 4);
	test_assert(t != NULL);
	test_assert(IsTopologyReversible(t) == false);
	test_assert(GetReceiverReverse(t, 0, DIRECTION_RANDOM) == false);

	/* Built-in RNG still works normally */
	lp_id_t r = GetReceiver(t, 0, DIRECTION_RANDOM);
	test_assert(r < CountRegions(t));
	test_assert(GetReceiverReverse(t, 0, DIRECTION_RANDOM) == false);

	/* Non-reversible external RNG */
	struct mock_rng_ctx ctx = { .seed = 1, .step = 0 };
	test_assert(SetTopologyRNG(t, &mock_nonreversible_rng, &ctx) == true);
	test_assert(IsTopologyReversible(t) == false);
	test_assert(GetReceiverReverse(t, 0, DIRECTION_RANDOM) == false);

	/* Invalid arguments */
	test_assert(SetTopologyRNG(NULL, &mock_reversible_rng, &ctx) == false);
	struct topology_rng invalid_rng = { .random = NULL, .rewind = mock_rewind };
	test_assert(SetTopologyRNG(t, &invalid_rng, &ctx) == false);
	test_assert(IsTopologyReversible(NULL) == false);
	test_assert(GetReceiverReverse(NULL, 0, DIRECTION_RANDOM) == false);

	/* Reset back to built-in RNG */
	test_assert(SetTopologyRNG(t, NULL, NULL) == true);
	test_assert(IsTopologyReversible(t) == false);
	test_assert(GetReceiver(t, 0, DIRECTION_RANDOM) < CountRegions(t));

	ReleaseTopology(t);
	return 0;
}

static int test_independent_streams(_unused void *_)
{
	struct topology *t1 = InitializeTopology(TOPOLOGY_FCMESH, 1000);
	struct topology *t2 = InitializeTopology(TOPOLOGY_FCMESH, 1000);
	test_assert(t1 != NULL && t2 != NULL);

	/* Standalone built-in streams should differ */
	int diffs = 0;
	for(int i = 0; i < 16; i++) {
		if(GetReceiver(t1, 0, DIRECTION_RANDOM) != GetReceiver(t2, 0, DIRECTION_RANDOM))
			diffs++;
	}
	test_assert(diffs > 0);

	/* External streams: advancing/rewinding t1 does not affect t2 */
	struct mock_rng_ctx ctx1 = { .seed = 10, .step = 0 };
	struct mock_rng_ctx ctx2 = { .seed = 20, .step = 0 };
	test_assert(SetTopologyRNG(t1, &mock_reversible_rng, &ctx1) == true);
	test_assert(SetTopologyRNG(t2, &mock_reversible_rng, &ctx2) == true);

	lp_id_t r2_first = GetReceiver(t2, 0, DIRECTION_RANDOM);
	test_assert(GetReceiverReverse(t2, 0, DIRECTION_RANDOM) == true);

	(void)GetReceiver(t1, 0, DIRECTION_RANDOM);
	(void)GetReceiver(t1, 0, DIRECTION_RANDOM);
	test_assert(ctx2.step == 0);
	test_assert(GetReceiver(t2, 0, DIRECTION_RANDOM) == r2_first);

	ReleaseTopology(t1);
	ReleaseTopology(t2);
	return 0;
}

static int test_all_geometries_reversible(_unused void *_)
{
	struct topology *t;

	t = InitializeTopology(TOPOLOGY_HEXAGON, 4, 4);
	test_assert(verify_geometry_reversibility(t, 5) == 0);
	test_assert(verify_geometry_reversibility(t, 0) == 0);
	ReleaseTopology(t);

	t = InitializeTopology(TOPOLOGY_SQUARE, 4, 4);
	test_assert(verify_geometry_reversibility(t, 5) == 0);
	test_assert(verify_geometry_reversibility(t, 0) == 0);
	ReleaseTopology(t);

	t = InitializeTopology(TOPOLOGY_TORUS, 4, 4);
	test_assert(verify_geometry_reversibility(t, 5) == 0);
	ReleaseTopology(t);

	t = InitializeTopology(TOPOLOGY_TORUS_ND, 3, 3, 3, 3);
	test_assert(verify_geometry_reversibility(t, 13) == 0);
	ReleaseTopology(t);

	t = InitializeTopology(TOPOLOGY_FCMESH, 10);
	test_assert(verify_geometry_reversibility(t, 3) == 0);
	ReleaseTopology(t);

	t = InitializeTopology(TOPOLOGY_FCMESH, 1);
	test_assert(verify_geometry_reversibility(t, 0) == 0);
	ReleaseTopology(t);

	t = InitializeTopology(TOPOLOGY_BIDRING, 8);
	test_assert(verify_geometry_reversibility(t, 4) == 0);
	ReleaseTopology(t);

	t = InitializeTopology(TOPOLOGY_RING, 8);
	test_assert(verify_geometry_reversibility(t, 4) == 0);
	ReleaseTopology(t);

	t = InitializeTopology(TOPOLOGY_STAR, 8);
	test_assert(verify_geometry_reversibility(t, 0) == 0);
	test_assert(verify_geometry_reversibility(t, 3) == 0);
	ReleaseTopology(t);

	t = InitializeTopology(TOPOLOGY_GRAPH, 4);
	test_assert(AddTopologyLink(t, 0, 1, 0.5) == true);
	test_assert(AddTopologyLink(t, 0, 2, 0.5) == true);
	test_assert(verify_geometry_reversibility(t, 0) == 0);
	/* Sink node with 0 outgoing edges */
	test_assert(verify_geometry_reversibility(t, 3) == 0);
	ReleaseTopology(t);

	return 0;
}

static int test_non_random_direction_zero_steps(_unused void *_)
{
	struct topology *t = InitializeTopology(TOPOLOGY_TORUS, 4, 4);
	struct mock_rng_ctx ctx = { .seed = 99, .step = 42 };
	test_assert(SetTopologyRNG(t, &mock_reversible_rng, &ctx) == true);

	test_assert(GetReceiver(t, 0, DIRECTION_E) == 1);
	test_assert(ctx.step == 42);
	test_assert(GetReceiverReverse(t, 0, DIRECTION_E) == true);
	test_assert(ctx.step == 42);

	/* Out-of-bounds from returns false */
	test_assert(GetReceiverReverse(t, 999, DIRECTION_RANDOM) == false);
	test_assert(ctx.step == 42);

	ReleaseTopology(t);
	return 0;
}

int main(void)
{
	test("Default RNG is not reversible", test_default_not_reversible, NULL);
	test("Independent per-topology RNG streams", test_independent_streams, NULL);
	test("Reversibility across all geometries", test_all_geometries_reversible, NULL);
	test("Non-random directions consume zero steps", test_non_random_direction_zero_steps, NULL);
}
