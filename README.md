# Mountain Label Placement Framework

MLPF is a prototype for placing mountain peak labels in an interactive terrain view. It accompanies my bachelor's thesis at TU Wien and includes tools to configure and benchmark the implemented label placement algorithm.

![Application Demo](demo-figure.jpg)


## Build and run

The project should build on Windows and Linux. Requirements are C++20, OpenGL 4.3, and CMake 3.20. Clone the repo, update submodules, then run CMake. Launch the executable from the root directory so that it correctly loads its data and shaders.

```bash
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/mlpf.exe
```


## Third-party data

The repository contains a base orthophoto image of Austria (`data/assets/aut-base.png`) and a handful of orthofoto and elevation data tiles (`data/map/`). 
These third party data are subject to the respective original terms of use.

**Orthophoto imagery**
- Source: [basemap.at](https://basemap.at/)
- Licence: CC BY 4.0

**Digital elevation data (HGT)**
- Source: [Viewfinder Panoramas](https://viewfinderpanoramas.org/dem1.html)
- Author: Jonathan de Ferranti
