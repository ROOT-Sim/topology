# ROOT-Sim Topology Library

[![Continuous Integration](https://github.com/ROOT-Sim/topology/actions/workflows/ci.yml/badge.svg)](https://github.com/ROOT-Sim/topology/actions/workflows/ci.yml)
[![GitHub issues](https://img.shields.io/github/issues/ROOT-Sim/topology)](https://github.com/ROOT-Sim/cROOT-Sim/issues)
[![REUSE status](https://api.reuse.software/badge/github.com/ROOT-Sim/topology)](https://api.reuse.software/info/github.com/ROOT-Sim/topology)

*Brought to you by the [High Performance Computing & Simulation (HPCS)](https://hpcs.ing.uniroma2.it/) Research Group*

----------------------------------------------------------------------------------------

## Overview

The ROOT-Sim Topology Library provides a collection of common topological structures designed for simulation models. It is a companion library for the [ROOT-Sim](https://github.com/ROOT-Sim/cROOT-Sim) framework, facilitating the setup and management of simulated physical or logical communication networks among Logical Processes (LPs).

## Features

This library supports mapping, adjacency management, and random neighbor selection for a variety of geometries:

*   **Linear/Ring Structures:** Rings and Bidirectional Rings.
*   **Grid Structures:** Square meshes, Hexagonal meshes, and Tori.
*   **Centralized Structures:** Star topologies.
*   **Fully Connected:** Fully Connected Meshes (FCMESH).
*   **Arbitrary Graphs:** Custom Graph topologies with probability-weighted edges and custom data.
*   **Pluggable & Reversible RNG:** Independent built-in RNG stream per topology by default, with optional user-supplied RNG callbacks (`random` and `rewind`) for custom streams and reversible random neighbor selection.

## Pluggable RNG and Reversibility

By default, each `struct topology` uses an independent built-in PRNG stream (lazily allocated on the first `DIRECTION_RANDOM` query) and does **not** support reversibility. This allows the library to be used standalone without external dependencies.

To plug in any external RNG—and optionally enable reversibility—define a `struct topology_rng` vtable and attach it to a topology via `SetTopologyRNG()`:

```c
struct topology_rng {
	double (*random)(void *ctx);             // Required: uniform double in [0, 1)
	void (*rewind)(void *ctx, uint64_t steps); // Optional: NULL disables reversibility
};

bool SetTopologyRNG(struct topology *topology, const struct topology_rng *rng, void *ctx);
bool IsTopologyReversible(const struct topology *topology);
bool GetReceiverReverse(struct topology *topology, lp_id_t from, enum topology_direction direction);
```

- The `struct topology_rng` passed to `SetTopologyRNG()` must outlive the topology (typically `static const`).
- Passing `rng = NULL` resets the topology back to its built-in RNG stream.
- When `rewind` is provided, `IsTopologyReversible(topology)` returns `true` and `GetReceiverReverse(topology, from, direction)` rewinds the exact number of RNG draws consumed by the corresponding `GetReceiver()` call (returning `true` on success, `false` if reversibility is unsupported or arguments are invalid).

### Example: Using ROOT-Sim's Reversible RNG (`librsrng`)

Any RNG that provides a `[0, 1)` uniform draw (and optionally a multi-step rewind) can be plugged in. As an example, here is how to bind ROOT-Sim's `ROOT-Sim/random.h`:

```c
#include <ROOT-Sim/topology.h>
#include <ROOT-Sim/random.h>

static double rs_random(void *ctx)
{
	return Random((struct rng_t *)ctx);
}

static void rs_rewind(void *ctx, uint64_t steps)
{
	RandomRewind((struct rng_t *)ctx, steps);
}

static const struct topology_rng rootsim_rng = {
	.random = rs_random,
	.rewind = rs_rewind,
};

// Initialize a dedicated RNG stream for this topology
struct rng_t topo_stream;
initialize_stream(stream_id, &topo_stream);

struct topology *t = InitializeTopology(TOPOLOGY_TORUS, 8, 8);
SetTopologyRNG(t, &rootsim_rng, &topo_stream);

// Forward execution
lp_id_t next = GetReceiver(t, me, DIRECTION_RANDOM);

// Reverse execution (e.g., during a PDES rollback)
GetReceiverReverse(t, me, DIRECTION_RANDOM);
```

## Integration

To use the topology library in your simulation models, include the main header:

```c
#include <ROOT-Sim/topology.h>
```

This is a CMake-based C11 project. To build and link the library, ensure you have a C11-compliant compiler (like Clang or GCC) and CMake 3.12 or newer.

```bash
mkdir build
cd build
cmake ..
make
```

## License

This project is licensed under the GPL-3.0-only license. See the `LICENSES` directory or the REUSE configuration for more details.
