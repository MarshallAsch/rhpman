[![Clang-format](https://github.com/MarshallAsch/rhpman/actions/workflows/clang-format.yml/badge.svg)](https://github.com/MarshallAsch/rhpman/actions/workflows/clang-format.yml)
[![build-ns3](https://github.com/MarshallAsch/rhpman/actions/workflows/ns3-build.yml/badge.svg)](https://github.com/MarshallAsch/rhpman/actions/workflows/ns3-build.yml)
[![Create Docker Container](https://github.com/MarshallAsch/rhpman/actions/workflows/deployment.yml/badge.svg)](https://github.com/MarshallAsch/rhpman/actions/workflows/deployment.yml)
![GitHub](https://img.shields.io/github/license/marshallasch/rhpman?style=plastic)
![Lines of code](https://img.shields.io/tokei/lines/github/marshallasch/rhpman?style=plastic)
![NS3 version](https://img.shields.io/badge/NS--3-3.49-blueviolet?style=plastic)
[![DOI](https://zenodo.org/badge/329723579.svg)](https://zenodo.org/badge/latestdoi/329723579)


# rhpman-sim

This NS-3 simulator code module that attempts to implement the RHPMAN scheme
and reproduce its performance evaluation as described by the following paper:

> K. Shi and H. Chen, "RHPMAN: Replication in highly partitioned mobile
> ad hoc networks," International Journal of Distributed Sensor Networks
> Jul. 2014.


This repository is a continuation of the work started by Keefer Rourke to complete
the implementation. 


## Motivation

Our lab<sup>[1]</sup> is investigating ad-hoc mobile mesh networks (MANETs) and
their properties with the hopes that we may inform development of quality mesh
network protocols and network applications.
A challenge with MANETs is their inherently mobile nature.
Much research has been done to discover good algorithms for data distribution
and replication within MANETs, however many of these studies are unreproducible
as-is.

Having identified the RHPMAN scheme as described by Shi and Chen 2014 as a
promising data replication scheme, this project was created to attempt to
implement it on the [ns-3 simulator](https://www.nsnam.org/), and run the scheme
under a similar setting as is described in the performance evaluation conducted
by Shi and Chen.

*Note*: Shi and Chen used the OPNET simulator for their study, however this
simulator does not appear to be widely available anymore. Hence, we have chosen
to use the latest version of the popular ns-3 network simulator instead.

## Building this project

Reproducibility is key in simulation studies, so here's how to build the
project!

 1. This module makes use of [Google protocol buffers] for the network serialization
    install the `protoc` code generator and the protobuf C++ library on your system
    (e.g. `apt install protobuf-compiler libprotobuf-dev` or `brew install protobuf`).
    [instructions](https://grpc.io/docs/protoc-installation/)

 2. Make sure that you have a C++ compiler and the other dependencies required by
    ns-3.49 installed on your system (g++ >= 11.1 or clang++ >= 17, CMake >= 3.25,
    Python >= 3.10; see https://www.nsnam.org/docs/installation/html/ for the ns-3
    installation instructions).

 3. Download a copy of the ns-3.49 release.

    ```sh
    wget https://www.nsnam.org/releases/ns-3.49.tar.bz2
    tar xjvf ns-3.49.tar.bz2
    ```

 4. Change directories to the `contrib/` folder of the ns-3.49 source
    distribution.

    ```sh
    cd ns-3.49/contrib/
    ```

 5. Clone this repository.

    ```sh
    git clone git@github.com:marshallasch/rhpman.git
    ```

 6. Change directory back to the `ns-3.49` folder of the source distribution
   and configure and build ns-3 (including this module) with the `ns3` tool.

   ```sh
   cd ..
   ./ns3 configure --enable-tests --enable-examples
   ./ns3 build
   ```

 7. From the `ns-3.49` folder run the simulation through the `ns3` tool.

   ```sh
   ./ns3 run 'rhpman-example'
   ```

 8. The unit tests can be run with `./test.py -s rhpman`.

## Running the simulation

If you're familiar with ns-3, then you should know that the simulation is run
via the `ns3` build tool. Arguments to this program *must* be part of the same
string that is passed to `./ns3 run` (that's just how it works :shrug:).

Every parameter of the simulation is configurable. Run the following to see
all the configurable parameters. The default values are as described in the
RHPMAN paper cited at the top of this document.

```
./ns3 run 'rhpman-example --printHelp'  # <-- mind the quotes!
```

The `--radioModel` parameter selects the wifi channel. `disk` (the default)
is an ideal disk: full connectivity within `--wifiRadius`, none beyond it, as
in the RHPMAN paper. `ns3` uses ns-3's default `LogDistance` propagation loss
with the `--wifiRadius` cutoff on top; on ns-3.49 this limits the usable range
to roughly 51 m because of the -82 dBm preamble detection threshold.
`realistic` is a pedestrian/handset radio: 802.11n (HT) ad-hoc on 2.4 GHz
channel 6 (20 MHz) using `SpectrumWifiPhy` on a `MultiModelSpectrumChannel`,
18 dBm transmit power, `MinstrelHt` rate control and the 3GPP TR 38.901 UMi
street canyon path loss (`ThreeGppUmiStreetCanyonPropagationLossModel`) with
LOS/NLOS states (redrawn every 10 s per link) and log-normal shadowing. All
antennas are 1.5 m above the ground. There is no range cutoff, so
`--wifiRadius` is ignored. A link works when the received power is above the
-82 dBm preamble detection threshold: the median 1-hop range is about 85 m,
and with shadowing ~91% of links work at 50 m, ~56% at 80 m, ~35% at 100 m and
~8% at 150 m.

| `--radioModel` | PHY / standard | Propagation | Range |
| --- | --- | --- | --- |
| `disk` (default) | Yans, 802.11b | none, hard cutoff | `--wifiRadius` (100 m) |
| `ns3` | Yans, 802.11b | LogDistance + cutoff | ~51 m |
| `realistic` | Spectrum, 802.11n 2.4 GHz | 3GPP UMi street canyon + shadowing | ~84 m median |

`--bodyLoss=<dB>` (realistic radio only, default 0 = off; any other radio
model rejects a non-zero value) adds directional body shadowing for a phone
carried in a pocket (`rhpman::BodyShadowingLossModel`, chained after the 3GPP
loss). Each node gets a pocket direction relative to its body heading, drawn
once from `45,-45,135,-135` degrees (front/back trouser pockets, the
`PocketAngles` attribute); the heading follows the node's velocity and is kept
while it stands still (random before it first moves). Each end of a link adds
0 dB while the other node is on the phone's exposed half and rises as a raised
cosine, `L/2 (1 - cos(pi (theta - 90)/90))`, to `L` = `--bodyLoss` when the
body is directly in between; the link loss is the sum of both ends, so it is
the same in both directions. At 2.4 GHz a body between a phone in a rear
pocket and the receiver costs about 15 dB (Leith & Farrell, "Coronavirus
contact tracing: evaluating the potential of using Bluetooth received signal
strength for proximity detection", arXiv:2006.06822); user orientation studies
report up to ~20 dB. 10-15 dB is a reasonable range.

The `--mobilityModel` parameter selects how nodes move.

| `--mobilityModel` | Description |
| --- | --- |
| `community` (default) | The RHPMAN paper setup: `--gridRows` x `--gridCols` partitions with `--partitionNodes` nodes random-walking inside each, plus travellers random-walking the whole area. |
| `gauss-markov` | `GaussMarkovMobilityModel` over the whole area. Each node's mean speed is drawn from U(`--pbnVelocityMin`, `--pbnVelocityMax`) (1-10 m/s by default), updated every 1 s with memory alpha = 0.85, speed noise N(0, 1) bounded to +-2 m/s, direction noise N(0, 0.2) bounded to +-0.4 rad. |
| `steady-state-rwp` | `SteadyStateRandomWaypointMobilityModel` over the whole area, speeds U(`--pbnVelocityMin`, `--pbnVelocityMax`), pauses U(0, 30) s, starting in the steady state. |
| `trace` | Replays the ns-2 mobility trace given with `--mobilityTrace=<path>` through `Ns2MobilityHelper`. Trace node `i` drives simulation node `i`; the trace must set an initial `X_` and `Y_` for every node `0 .. totalNodes-1`. |

Partitions and travellers only exist for `community`; the other models ignore
`--gridRows`, `--gridCols`, `--partitionNodes` and the traveller parameters.
Nothing else in the module depends on partitions (data owners are picked at
random from all nodes).

### Energy models

`--energyModel` selects the node batteries.

| `--energyModel` | Description |
| --- | --- |
| `battery` (default) | Every node has a full Panasonic CGR18650DA Li-ion cell (`GenericBatteryModel`) with the ns-3 default `WifiRadioEnergyModel` currents. |
| `none` | No energy source or device models; the energy level is always 1, so nodes never step down for a low battery. |
| `phone` | A smartphone fleet read from `--deviceProfiles=<file>` (default `examples/config/device-profiles.textproto`). |

The device profile file is protobuf text format; the schema with every field
is `model/proto/device-profiles.proto` and a bad file stops the run with the
offending field named. It lists weighted profiles (share of the fleet), each
with a battery (a `GenericBatteryModel` preset, optionally rescaled with
`design_capacity_ah`, or explicit parameters), its state of health (capacity
and internal resistance factor ranges, drawn per device), Wi-Fi radio
currents, optional screen/background use (exponential on/off sessions through
a `SimpleDeviceEnergyModel`) and optional charging, plus the initial charge
distribution. The initial state of charge is set with
`GenericBatteryModel::SetDrainedCapacity` (it has no initial charge
attribute), so no energy is drained in simulated time and no callback fires.

Charging: a phone whose state of charge drops below its `go_home_soc` walks
home in a straight line (`walk_speed_mps`), charges there without moving
(radio and RHPMAN keep running) at `charge_current_a` (tapering above
`taper_start_soc`) until its `stop_soc`, then moves on from home with its
normal mobility model. Home is the node's initial position (inside its
partition for `community`). The mobility model is wrapped in a
`HomeChargingMobilityModel` that the node, the PHY and the loss models see.
With `--mobilityModel=trace` the trace dictates every position, so charging is
disabled (warning at startup). The low battery step down is unchanged: a
replica holder that goes home only steps down through `--lowPowerThreshold`.
With `phone` the stats also print `TotalChargeTrips` and
`TotalChargingTime` (seconds of completed charging sessions).

The shipped profiles (sources in the file):

| Profile | Share | Design capacity | State of health | Internal resistance |
| --- | --- | --- | --- | --- |
| `typical-1yr` | 70% | 4.5 Ah | 88-92% | x1.10-1.25 |
| `new` | 15% | 4.5 Ah | 97-100% | x1.00-1.05 |
| `old-2-3yr` | 15% | 4.0 Ah | 78-85% | x1.3-1.6 |

All use the Panasonic CGR18650DA discharge curve scaled to the design
capacity (no phone cell ships with ns-3). SoH: Li-ion phone cells keep ~80% of
their design capacity after ~500 full cycles (Apple, "iPhone battery and
performance"), so ~88-92% after a year. Wi-Fi currents are the TI WL1837MOD
datasheet values (RX 58-69 mA, TX 238 mA, power save idle 0.75 mA). Screen:
1 min sessions, on ~15% of the time at 250 mA, 12 mA standby. Charging: home
below 15-25%, 1.4 m/s, 3 A (2 A for the old profile) tapering above 80%, stop
at 80-100%. Initial charge: 85% of phones at 80-100%, the rest at 40-80%.

### Human mobility traces with BonnMotion

[BonnMotion](https://sys.cs.uos.de/bonnmotion/) can generate SLAW and SMOOTH
human mobility traces and export them to the ns-2 format.
`scripts/gen-bonnmotion-trace.sh [output-dir] [seed]` runs the following
commands (160 nodes, 1000 x 1000 m, 2400 s) when `bm` is on the `PATH`:

```sh
bm -f slaw-160 SLAW -n 160 -x 1000 -y 1000 -d 2400 -R 7 \
   -w 1000 -p 10 -P 50 -b 1 -h 0.75 -l 3 -r 50 -Q 5 -W 5
bm -f smooth-160 SMOOTH -n 160 -x 1000 -y 1000 -d 2400 -R 7 \
   -g 100 -h 30 -k 1.45 -l 1 -m 1000 -o 1.5 -p 10 -q 600
bm NSFile -f slaw-160 -b     # -> slaw-160.ns_movements
bm NSFile -f smooth-160 -b   # -> smooth-160.ns_movements
```

`-b` stops `NSFile` adding its default 10 m border around the area. Then run:

```sh
./ns3 run 'rhpman-example --mobilityModel=trace --mobilityTrace=/abs/path/slaw-160.ns_movements'
```

`test/data/smoke-trace-160.ns_movements` is a small hand-made trace (grid
start, slow walks between grid points) used only by the unit tests and as a
smoke test. It is not a human mobility model; do not use it for results.

You can view an animation of the simulation using `NetAnim`, which is
available from https://gitlab.com/nsnam/netanim. To do so, run the following:

```
./ns3 run 'rhpman-example --animation-xml=path/to/rhpman.xml'
```

This will generate an XML file at the specified path. You can then open this
file with `NetAnim` to view what happens during the simulation run.


## Building the container

This takes a very long time.

```bash
$ docker build \
         --build-arg VCS_REF=$(git rev-parse -q --verify HEAD) \
         --build-arg BUILD_DATE=$(date -u +"%Y-%m-%dT%H:%M:%SZ") \
         --build-arg BUILD_PROFILE=debug \
         -t marshallasch/rhpman:latest .
```

The build variant can be configured using the `BUILD_PROFILE` `build-arg`, it can be set to either `debug`, `release`, or `optimized`.
It is set to `debug` by default.


## Running the container

For convenience this simulation experiment has also been packaged as a prebuilt docker image so that you do not need to install any of the dependencies or compile the simulator yourself. 

There are two ways that the docker container can be used:

1. to run ns-3 simulations directly
2. to get a bash shell in a ns-3 installation


### Interactive bash terminal

The interactive shell will put you in the ns-3 root directory.
Depending on which docker image tag is used ns-3 can either be built in debug mode or optimized mode.
Then the ./ns3 command can be run manually.

```bash
docker run --rm -it marshallasch/rhpman:optimized bash
```


### To run ns-3 simulations

If anything other than `bash` is given as the command to the Docker container then the command will
be passed to `./ns3 run "rhpman-example <command>"` to run a simulation using the flags.

```bash
docker run --rm marshallasch/rhpman:optimized --printHelp
```

### To run all of the simulation experiments

When the `sem` command is given to the docker container all of the simulations will be run and the figures will be generated. 
**WARNING: This will run 7800 experiments that take ~20 minutes each.**
This will attempt to run the simulations in parallel, one per thread.
The number of simultaneous simulations can be changed by setting the `NUM_THREADS` environment variable to the number of threads that should be used. 
When `NUM_THREADS=0` all threads will be used. 
The results will be placed in the `/results` folder. 

```bash
docker run --rm -v "$(pwd)/results:/results" marshallasch/rhpman:optimized sem
```

## Code style

This project is formatted according to the `.clang-format` file included in this
repository. It intentionally deviates from the code style used by the ns-3
library and simulator developers.


## Important assumptions

This **MUST** be run only on IPv4 based networks, the node ID that is used is a 32 bit
identifier that is equal to the IPv4 address of the node.
This ID is used to communicate and assign the nodes as replica holder nodes.
This could be modified to use IPv6 addresses by using a 128 bit value instead. 

Currently the implementation does not support data updates, which was part of the origional description of the algorithm. 
See Issue #10 for more information on that. 

## Getting Help, Contributions, and Feature Requests 

Open an issue for any feature additions, bug reports, or for any support questions.
Contributions to the project are welcome and there is a [Contribution Guide](CONTRIBUTING.md), that can be followed for any modifications or new features. 
We would suggest opening an issue on this project first so it can be discussed and the implementation can be thought about before work begins. 

## License

While ns-3 is itself licensed under the GNU General Public License v2, the code
in this repository is made available under the Internet Systems Consortium (ISC)
License.

A copy of this license is included in this repository, and embedded in the top
of each source file.

<!-- links -->

[1]: https://danielgillis.wordpress.com/students/
[Google Protbuf]: https://developers.google.com/protocol-buffers
