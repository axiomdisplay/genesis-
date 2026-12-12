"""GENESIS example: plot one experiment output.

The script reads one experiment record written by `genesis run` and plots
the body trajectories and the energy history. It is an inspection aid for
experiment data, not part of the simulation engine.

Usage:
    python3 plot_experiment.py <result.genesis.json> [--output <directory>]

Dependencies: matplotlib. The plotting dependency is optional and belongs to
this example only; the engine itself has no Python dependency.

The figure shows the unit labels recorded in the experiment, the
experiment name, and the model identifier, so a plot never separates data
from its provenance.
"""

from __future__ import annotations

import argparse
import json
import math
from pathlib import Path


def load_record(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as stream:
        return json.load(stream)


def main() -> int:
    parser = argparse.ArgumentParser(description="Plot one GENESIS experiment record.")
    parser.add_argument("record", type=Path, help="Path to the experiment record.")
    parser.add_argument("--output", type=Path, default=Path("."),
                        help="Directory for the written figures.")
    arguments = parser.parse_args()

    import matplotlib.pyplot as plt

    record = load_record(arguments.record)
    experiment = record["experiment"]
    labels = experiment["units"]["labels"]
    trajectory_block = record["trajectory"]
    samples = trajectory_block["samples"]
    masses = trajectory_block.get("masses", record["initial_state"]["masses"])

    name = experiment["name"]
    model = experiment["model"]

    figure, (orbit_axis, energy_axis) = plt.subplots(1, 2, figsize=(11.0, 5.0))

    body_count = len(samples[0]["positions"])
    for body in range(body_count):
        x_values = [sample["positions"][body][0] for sample in samples]
        y_values = [sample["positions"][body][1] for sample in samples]
        orbit_axis.plot(x_values, y_values, marker=".", markersize=2,
                        linestyle="-", linewidth=0.8,
                        label=f"body {body} (m = {masses[body]})")
    orbit_axis.set_xlabel(f"x [{labels['length']}]")
    orbit_axis.set_ylabel(f"y [{labels['length']}]")
    orbit_axis.set_title(f"{name}: trajectory")
    orbit_axis.legend(loc="best", fontsize=8)
    orbit_axis.set_aspect("equal", adjustable="datalim")

    times = [sample["time"] for sample in record["diagnostics"]["samples"]]
    total = [sample["total_energy"] for sample in record["diagnostics"]["samples"]]
    kinetic = [sample["kinetic_energy"] for sample in record["diagnostics"]["samples"]]
    potential = [sample["potential_energy"]
                 for sample in record["diagnostics"]["samples"]]
    energy_axis.plot(times, total, label="total, sampled values joined by lines")
    energy_axis.plot(times, kinetic, label="kinetic")
    energy_axis.plot(times, potential, label="potential")
    energy_axis.set_xlabel(f"t [{labels['time']}]")
    energy_axis.set_ylabel(f"energy [{labels['energy']}]")
    energy_axis.set_title("Energy history")
    energy_axis.legend(loc="best", fontsize=8)

    unit_note = ("normalized units" if experiment["units"]["system"] == "normalized"
                 else "SI units")
    figure.suptitle(f"GENESIS experiment '{name}', model {model}, {unit_note}",
                    fontsize=10)
    figure.tight_layout()

    output_path = arguments.output / f"{name}.png"
    figure.savefig(output_path, dpi=150)
    print(f"Wrote {output_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
