# copy_library_to_projects.ps1
#
# standardized_shapes is the home of the standardized library. Every other standardized project carries an identical
# copy of it, so each project folder can be zipped and built in ANY LabCompiler (the course's has no my_lib):
#
#   <project>/my_lib/             all of standardized_shapes/my_lib/
#   <project>/*.glsl              lighting.glsl and the six shaders (flat, gouraud, phong)
#   <project>/glad/gl.h           the small door to the glad of the LabCompiler
#   <project>/CMakeLists.txt      the same for every project (it takes the name of its folder)
#
# Run it after changing anything in standardized_shapes/my_lib or its .glsl files. From glfw-master/OwnProjects:
#     powershell -ExecutionPolicy Bypass -File standardized_shapes\copy_library_to_projects.ps1
# A project's OWN files (main.cpp, rubik_cube.hpp, README.md...) are never touched.

$here = Split-Path -Parent $MyInvocation.MyCommand.Path   # standardized_shapes
$own_projects = Split-Path -Parent $here                    # glfw-master/OwnProjects

$projects = @(
    'standardized_rubik_cube',
    'standardized_moises_splits_the_ocean',
    'hw0_1_lighting',
    'hw0_2_lighting_basic_shapes',
    'hw0_3_lighting_basic_shapes_teapot'
)

$shaders = @(
    'lighting.glsl',
    'flat_vertex.glsl', 'flat_fragment.glsl',
    'gouraud_vertex.glsl', 'gouraud_fragment.glsl',
    'phong_vertex.glsl', 'phong_fragment.glsl'
)

foreach ($project in $projects) {
    $dir = Join-Path $own_projects $project
    if (-not (Test-Path $dir)) { Write-Host "skipped $project (no folder)"; continue }

    New-Item -ItemType Directory -Force (Join-Path $dir 'my_lib') | Out-Null
    Copy-Item (Join-Path $here 'my_lib\*') (Join-Path $dir 'my_lib') -Force
    foreach ($shader in $shaders) { Copy-Item (Join-Path $here $shader) $dir -Force }

    New-Item -ItemType Directory -Force (Join-Path $dir 'glad') | Out-Null
    Copy-Item (Join-Path $here 'glad\gl.h') (Join-Path $dir 'glad') -Force
    Copy-Item (Join-Path $here 'CMakeLists.txt') $dir -Force
    Write-Host "updated $project"
}
