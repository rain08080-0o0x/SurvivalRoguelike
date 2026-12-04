#include "NarakuMapData.h"
#include "NarakuTerrainCollision.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <string>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition) throw std::runtime_error(message);
    }

    void WriteFixture(const std::string& text)
    {
        std::ofstream file("Assets/Maps/fixture.json");
        file << text;
        Require(static_cast<bool>(file), "Could not write fixture");
    }
}

int main()
{
    try
    {
        auto map = NarakuMap::CreateDefaultMap();
        NarakuMap::EnvironmentObject object;
        object.modelId = "web-camp";
        object.layerId = map.terrainLayers.front().id;
        object.followTerrain = false;
        object.worldY = 12.75f;
        map.environmentObjects.push_back(object);
        for (int role = 0; role < 4; ++role)
        {
            NarakuMap::CollisionBox box;
            box.id = "building-" + std::to_string(role);
            box.centerX = role * 2.25f;
            box.centerY = -8.5f;
            box.centerZ = 1.25f;
            box.sizeX = 2.5f;
            box.sizeY = 0.25f;
            box.sizeZ = 1.5f;
            box.rotationYDegrees = 37.5f;
            box.role = static_cast<NarakuMap::CollisionBoxRole>(role);
            map.collisionBoxes.push_back(box);
        }
        std::string error;
        Require(NarakuMap::SaveMap(L"roundtrip.json", map, &error), error.c_str());
        NarakuMap::MapData restored;
        Require(NarakuMap::LoadMap(L"roundtrip.json", restored, &error), error.c_str());
        Require(restored.collisionBoxes.size() == 4, "Multiple boxes were lost");
        for (int index = 0; index < 4; ++index)
        {
            const auto& box = restored.collisionBoxes[index];
            Require(box.id == map.collisionBoxes[index].id &&
                box.role == map.collisionBoxes[index].role &&
                box.centerX == map.collisionBoxes[index].centerX &&
                box.centerY == -8.5f && box.centerZ == 1.25f &&
                box.sizeX == 2.5f && box.sizeY == 0.25f && box.sizeZ == 1.5f &&
                box.rotationYDegrees == 37.5f, "Box data did not round-trip");
        }
        Require(!restored.environmentObjects.front().followTerrain &&
            restored.environmentObjects.front().worldY == 12.75f, "Fixed model height was lost");
        const std::string legacy = R"({"version":3,"layers":[{"id":0,"gridWidth":2,"gridHeight":2,"cellSize":2,"heights":[0,0,0,0]}],
            "environmentObjects":[{"modelId":"legacy","layerId":0,"x":0,"z":0}]})";
        WriteFixture(legacy);
        Require(NarakuMap::LoadMap(L"fixture.json", restored, &error), "Legacy v3 map did not load");
        Require(restored.collisionBoxes.empty() && restored.environmentObjects.front().followTerrain,
            "Legacy map defaults changed");
        const std::string prefix = R"({"version":4,"layers":[{"id":0,"gridWidth":2,"gridHeight":2,"cellSize":2}], "collisionBoxes":)";
        const std::string box = R"({"id":"wall","role":"wall","centerX":0,"centerY":0,"centerZ":0,"sizeX":1,"sizeY":1,"sizeZ":1,"rotationYDegrees":0})";
        WriteFixture(prefix + "[" + box + "," + box + "]}");
        Require(!NarakuMap::LoadMap(L"fixture.json", restored, &error), "Duplicate box IDs were accepted");
        std::string invalidBox = box;
        invalidBox.replace(invalidBox.find("\"sizeY\":1"), 9, "\"sizeY\":0");
        WriteFixture(prefix + "[" + invalidBox + "]}");
        Require(!NarakuMap::LoadMap(L"fixture.json", restored, &error), "Zero-size box was accepted");
        WriteFixture(prefix + "{} }");
        Require(!NarakuMap::LoadMap(L"fixture.json", restored, &error), "Invalid box collection was accepted");

        Assimp::Importer importer;
        const aiScene* scene = importer.ReadFile("seeker-camp.gltf",
            aiProcess_Triangulate | aiProcess_FlipUVs | aiProcess_PreTransformVertices);
        Require(scene != nullptr, importer.GetErrorString());
        unsigned int triangles = 0;
        for (unsigned int index = 0; index < scene->mNumMeshes; ++index)
        {
            const aiMesh* mesh = scene->mMeshes[index];
            Require(mesh->HasNormals(), "Imported geometry has no normals");
            triangles += mesh->mNumFaces;
            for (unsigned int vertex = 0; vertex < mesh->mNumVertices; ++vertex)
            {
                const auto& position = mesh->mVertices[vertex];
                Require(std::isfinite(position.x) && std::isfinite(position.y) && std::isfinite(position.z),
                    "Imported vertex is not finite");
            }
            aiColor3D color;
            Require(scene->mMaterials[mesh->mMaterialIndex]->Get(AI_MATKEY_COLOR_DIFFUSE, color) == AI_SUCCESS,
                "Imported color material was lost");
            int doubleSided = 0;
            Require(scene->mMaterials[mesh->mMaterialIndex]->Get(AI_MATKEY_TWOSIDED, doubleSided) == AI_SUCCESS && doubleSided,
                "Web terrain lost its double-sided material setting");
        }
        Require(triangles > 1000, "Exported camp geometry is incomplete");
        NarakuTerrain::Collision terrain;
        Require(terrain.Load("seeker-camp-collision.gltf", error), error.c_str());
        Require(terrain.Faces().size() > 6000, "Collision mesh was not loaded");
        float startY = 0;
        Require(terrain.FindFloor(22.52475f, 3.987f, 0.1f, startY), "Trial spawn has no floor");
        auto travel = [&](bool jump, bool reverse = false)
        {
            NarakuTerrain::Body body{ reverse ? NarakuTerrain::Point{0, startY, 0} :
                NarakuTerrain::Point{22.52475f, startY, 3.987f}, 0, true };
            const float distance = std::hypot(22.52475f, 3.987f);
            const float sign = reverse ? 1.0f : -1.0f;
            const float dx = sign * 22.52475f / distance, dz = sign * 3.987f / distance;
            for (int frame = 0; frame < 1000 &&
                (reverse ? body.feet.x < 22.5f : body.feet.x > -0.5f); ++frame)
            {
                float aheadY = -1000;
                const bool ahead = terrain.FindFloor(body.feet.x + dx * 0.30f,
                    body.feet.z + dz * 0.30f, body.feet.y + 0.1f, aheadY);
                if (jump && body.grounded && (!ahead || aheadY < body.feet.y - 0.6f))
                {
                    body.velocity = 4.45f; body.grounded = false;
                }
                terrain.Step(body, dx * 2.5f / 60, dz * 2.5f / 60, 1.0f / 60);
            }
            return body;
        };
        const auto jumped = travel(true);
        std::cout << "Camp route final: " << jumped.feet.x << "," << jumped.feet.y << "," << jumped.feet.z << "\n";
        Require(jumped.feet.x < -0.3f && jumped.grounded && std::fabs(jumped.feet.y) < 0.15f,
            "Could not reach camp using the game run/jump parameters");
        const auto walked = travel(false);
        Require(walked.feet.y < -5.0f, "The jump gap was filled with an invisible floor");
        const auto returned = travel(true, true);
        Require(returned.feet.x >= 22.5f && returned.grounded && std::fabs(returned.feet.y) < 0.15f,
            "Could not return from camp to the start");
        NarakuTerrain::Body belowCrown{{22.52475f, -3.0f, 3.987f}, 4.45f, false};
        float crownApex = belowCrown.feet.y;
        for (int index = 0; index < 60; ++index)
        {
            terrain.Step(belowCrown, 0, 0, 1.0f / 60);
            crownApex = std::max(crownApex, belowCrown.feet.y);
        }
        Require(crownApex < -2.1f, "Jump passed through the underside of a crown");
        NarakuTerrain::Collision boxes;
        NarakuMap::CollisionBox platform;
        platform.id = "platform";
        platform.sizeX = platform.sizeZ = 4;
        platform.sizeY = 0.2f;
        platform.role = NarakuMap::CollisionBoxRole::Floor;
        boxes.AddBoxes({platform});
        NarakuTerrain::Body falling{{0, 2, 0}, 0, false};
        for (int index = 0; index < 120; ++index) boxes.Step(falling, 0, 0, 1.0f / 60);
        Require(falling.grounded && std::fabs(falling.feet.y - 0.1f) < 0.001f,
            "Box platform did not support the body");
        NarakuMap::CollisionBox ceiling = platform;
        ceiling.id = "ceiling";
        ceiling.role = NarakuMap::CollisionBoxRole::Ceiling;
        ceiling.centerY = 1.7f;
        boxes.AddBoxes({ceiling});
        falling.velocity = 4.45f; falling.grounded = false;
        float highest = falling.feet.y;
        for (int index = 0; index < 60; ++index)
        {
            boxes.Step(falling, 0, 0, 1.0f / 60);
            highest = std::max(highest, falling.feet.y);
        }
        Require(highest <= 0.201f, "Head passed through the ceiling");
        NarakuMap::CollisionBox wall;
        wall.id = "thin-wall";
        wall.centerX = 1;
        wall.centerY = 1;
        wall.sizeX = 0.03f; wall.sizeY = 2; wall.sizeZ = 4;
        wall.rotationYDegrees = 25;
        wall.role = NarakuMap::CollisionBoxRole::Wall;
        boxes.AddBoxes({wall});
        Require(boxes.Raycast({-2,1,0}, {2,1,0}) < 4.0f,
            "Camera ray passed through a rotated wall");
        falling.feet = {-2, 0.1f, 0};
        boxes.Step(falling, 4, 0, 1.0f / 60);
        Require(falling.feet.x < 1.5f, "Fast movement passed through a thin rotated wall");
        const auto begin = std::chrono::steady_clock::now();
        std::size_t maxCandidates = 0;
        for (int index = 0; index < 10000; ++index)
        {
            const float t = static_cast<float>(index % 1000) / 1000;
            maxCandidates = std::max(maxCandidates, terrain.CandidateCount(22.52475f * t, 3.987f * t));
            float y = 0;
            terrain.FindFloor(22.52475f * t, 3.987f * t, 0.1f, y);
        }
        const auto milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        std::cout << "10,000 floor queries: " << milliseconds << " ms, max candidates " << maxCandidates << "\n";
        NarakuTerrain::Collision upperLayers;
        Require(upperLayers.Load("UpperLayers/upper-layers-collision.gltf", error), error.c_str());
        std::ifstream routeFile("UpperLayers/upper-layers-route.txt");
        std::vector<NarakuTerrain::Point> route;
        NarakuTerrain::Point point;
        while (routeFile >> point.x >> point.y >> point.z) route.push_back(point);
        Require(route.size() > 20, "First/second-layer route is incomplete");
        NarakuTerrain::Body walker{route.front(), 0, true};
        Require(upperLayers.FindFloor(walker.feet.x, walker.feet.z, walker.feet.y + 0.1f, walker.feet.y),
            "First-layer start has no floor");
        const auto destination = route.back();
        const auto outwardCount = route.size();
        for (std::size_t index = outwardCount - 1; index > 0; --index) route.push_back(route[index - 1]);
        int airFrames = 0;
        const auto walkBegin = std::chrono::steady_clock::now();
        std::size_t frames = 0;
        for (std::size_t index = 0; index < route.size(); ++index)
        {
            const auto target = route[index];
            const int limit = static_cast<int>(std::ceil(std::hypot(target.x - walker.feet.x,
                target.z - walker.feet.z) * 60 / 2.5f)) + 180;
            for (int frame = 0; frame < limit; ++frame)
            {
                const float dx = target.x - walker.feet.x, dz = target.z - walker.feet.z;
                const float distance = std::hypot(dx, dz);
                if (distance < 0.10f) break;
                upperLayers.Step(walker, dx / distance * 2.5f / 60, dz / distance * 2.5f / 60, 1.0f / 60);
                ++frames;
                airFrames = walker.grounded ? 0 : airFrames + 1;
                if (airFrames > 60) throw std::runtime_error("Route fall at waypoint " + std::to_string(index));
            }
            if (std::hypot(target.x - walker.feet.x, target.z - walker.feet.z) >= 0.10f)
                throw std::runtime_error("Route blocked at waypoint " + std::to_string(index) + ": " +
                    std::to_string(walker.feet.x) + "," + std::to_string(walker.feet.y) + "," + std::to_string(walker.feet.z));
            if (index == outwardCount - 1)
                Require(walker.grounded && std::fabs(walker.feet.y - destination.y) < 0.15f,
                    "Second-layer destination height is incorrect");
        }
        Require(walker.grounded && std::fabs(walker.feet.y - route.front().y) < 0.15f,
            "Could not return to the first-layer start");
        std::cout << "First/second-layer round trip: " << frames << " frames, " <<
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - walkBegin).count()
            << " ms.\n";
        std::cout << "OK: Map v4 round-trip, v3 defaults, invalid boxes, Assimp geometry/material import ("
            << triangles << " triangles), camp run/jump route and open gap.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
