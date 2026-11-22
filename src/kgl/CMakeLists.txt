# kgl (acs.exe's own D3D11 layer, docs/functions/kgl.md) over SDL_GPU: the
# DXBC reader, the Shader Model 4 to MSL translator, the images, the kgl API.
add_library(oac_kgl STATIC src/dxbc.cpp src/msl.cpp src/image.cpp src/kgl.cpp src/d3dx_mips.cpp src/d3dx_bc.cpp)
target_include_directories(oac_kgl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_kgl PUBLIC SDL3::SDL3 oac_flags)
# d3dx_mips: the library's float arithmetic, no contraction (rule 14).
target_link_libraries(oac_kgl PRIVATE oac_fp)
