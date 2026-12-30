// TextureFactory.h - surface textures: photo scans from assets/textures, or generated when a file is missing.
#pragma once
#include "MeshBuilder.h"

// albedo.a = roughness; normal = x, y, height (metalness in scanned models), occlusion
struct SurfaceTex { Texture2D albedo{}, normal{}; };
float TileMetres(int mat);                // metres covered by one repeat

class TextureFactory {
public:
    void Generate(int skip);      // CPU work, uses worker threads; skip: see LoadSurfaceImage
    void Upload();                // GPU work, main thread
    void Unload();
    SurfaceTex surf[M_COUNT]; bool scanned[M_COUNT]{};
    Texture2D particleAtlas{};    // 4x4 tiles, white with alpha
private:
    Image albedoImg[M_COUNT]{}, normalImg[M_COUNT]{}, atlasImg{};
};
