#include "NarakuTerrainCollision.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/material.h>
#include <assimp/postprocess.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <limits>
#include <set>

namespace NarakuTerrain
{
    namespace
    {
        // Radius は 衝突判定で使うプレイヤーの水平半径。面の登録範囲と壁から押し戻す距離に使う。
        constexpr float Radius = 0.30f;
        // Height は 足元から頭までの高さ。天井との交差と体が面に重なる高さ範囲の判定に使う。
        constexpr float Height = 1.40f;
        // CellSize は 衝突検索セルの幅。ワールド座標から面の候補を引くためのセル番号に変換する。
        constexpr float CellSize = 4.0f;
        // ワールド座標を空間検索用のセル番号へ変換する。
        int Cell(float value) { return static_cast<int>(std::floor(value / CellSize)); }
        // 点同士の差を取り移動方向や距離の計算に使うベクトルを返す。
        Point Sub(Point a, Point b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
        // 各辺と判定点の外積の符号を比較しXZ平面で三角形内にあるか判定する。
        bool Contains(const Face& face, float x, float z)
        {
            // minimum は これまでに調べた辺の外積の最小値。全ての外積が非負かを判定する。
            float minimum = std::numeric_limits<float>::max();
            // maximum は これまでに調べた辺の外積の最大値。全ての外積が非正かを判定する。
            float maximum = std::numeric_limits<float>::lowest();

            // 三角形の全辺を調べて外積の最小値と最大値を求める。全辺で符号が揃えば判定点は内側にある。
            for (int index = 0; index < 3; ++index)
            {
                const auto& a = face.points[index];
                const auto& b = face.points[(index + 1) % 3];
                const float cross = (b.x - a.x) * (z - a.z) - (b.z - a.z) * (x - a.x);
                minimum = std::min(minimum, cross);
                maximum = std::max(maximum, cross);
            }

            return minimum >= -0.00001f || maximum <= 0.00001f;
        }

        // 三角形の平面式から指定したXZ座標での床の高さを算出する。
        float HeightAt(const Face& face, float x, float z)
        {
            const auto& a = face.points[0];
            return a.y - (face.normal.x * (x - a.x) + face.normal.z * (z - a.z)) / face.normal.y;
        }

        // 頂点列を指定の高さで切り取り境界を横切る辺に交点を追加する。
        std::vector<Point> ClipHeight(const std::vector<Point>& points, float height, float sign)
        {
            // result は 処理の途中結果を保持し、呼び出し元へ返す値を組み立てる。
            std::vector<Point> result;

            // 頂点数と同じ回数だけ隣接する頂点の組を調べる。境界をまたぐ辺では切断面との交点を残す。
            for (std::size_t index = 0; index < points.size(); ++index)
            {
                const auto a = points[index];
                const auto b = points[(index + 1) % points.size()];
                // insideA は insideAのフラグ。条件分岐の切り替えに使う。
                const bool insideA = sign * (a.y - height) >= 0;
                // insideB は insideBのフラグ。条件分岐の切り替えに使う。
                const bool insideB = sign * (b.y - height) >= 0;

                if (insideA) result.push_back(a);
                if (insideA != insideB)
                {
                    // t は 辺上の位置を表す補間係数。交点や判定対象に最も近い点を求める。
                    const float t = (height - a.y) / (b.y - a.y);
                    result.push_back({ a.x + t * (b.x - a.x), height, a.z + t * (b.z - a.z) });
                }
            }

            return result;
        }
    }

    // glTFから衝突用三角形を読み込み床や壁として分類する。読み込みに失敗した場合はその理由を呼び出し元に返す。
    bool Collision::Load(const char* path, std::string& error)
    {
        std::ifstream file(path, std::ios::binary);
        // contents は contentsを保持し、条件を満たすか判定するために使う。
        const std::string contents((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

        if (!file || contents.empty()) { error = "Could not read collision mesh"; return false; }
        Assimp::Importer importer;
        // scene は ReadFileFromMemory から取得した シーン。後続処理を続けられるか判定するために使う。
        const aiScene* scene = importer.ReadFileFromMemory(contents.data(), contents.size(),
            aiProcess_Triangulate | aiProcess_PreTransformVertices, "gltf");
        if (scene == nullptr) { error = importer.GetErrorString(); return false; }
        // faces は 面一覧を保持し、条件を満たすか判定するために使う。
        std::vector<Face> faces;

        // メッシュの数だけ回りマテリアル名から面の用途を取得する。用途は傾斜と合わせて床の判定に使う。
        for (unsigned int meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex)
        {
            const aiMesh& mesh = *scene->mMeshes[meshIndex];
            // materialName は マテリアル 名前を保持し、Get に渡すときに使う。
            aiString materialName;
            scene->mMaterials[mesh.mMaterialIndex]->Get(AI_MATKEY_NAME, materialName);
            // kind は C_Str から取得した kind。後続の計算や参照に使う。
            const std::string kind = materialName.C_Str();

            // メッシュ内の全ての面を調べる。三角形は頂点と法線を取り出し衝突判定の候補に追加する。
            for (unsigned int index = 0; index < mesh.mNumFaces; ++index)
            {
                const aiFace& source = mesh.mFaces[index];

                if (source.mNumIndices != 3) continue;
                // face は 面を保持し、Sub に渡すときに使う。
                Face face;

                // 三角形の各頂点インデックスを使いメッシュから座標を取り出す。
                for (int vertex = 0; vertex < 3; ++vertex)
                {
                    const auto& p = mesh.mVertices[source.mIndices[vertex]];
                    face.points[vertex] = { p.x, p.y, p.z };
                }

                // u は Sub から取得した u。後続の計算や参照に使う。
                const auto u = Sub(face.points[1], face.points[0]);
                // v は Sub から取得した v。後続の計算や参照に使う。
                const auto v = Sub(face.points[2], face.points[0]);
                face.normal = { u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x };
                face.street = kind == "street";
                // tree は treeのフラグ。対象の状態を表すために使う。
                const bool tree = kind == "tree";
                face.floor = kind != "wall" &&
                    (tree ? face.normal.y : std::fabs(face.normal.y)) >= std::hypot(face.normal.x, face.normal.z);
                faces.push_back(face);
            }
        }

        if (faces.empty()) { error = "Collision mesh has no triangles"; return false; }
        SetFaces(std::move(faces));
        return true;
    }

    // 衝突面を入れ替え、高さの範囲と位置を使って周辺検索用のセルを組み直す。
    void Collision::SetFaces(std::vector<Face> faces)
    {
        m_faces = std::move(faces);
        m_cells.clear();

        // 全ての衝突面を一度ずつ処理する。法線と面の上下端を求めてからXZ範囲をセル番号に変換する。
        for (std::size_t index = 0; index < m_faces.size(); ++index)
        {
            auto& face = m_faces[index];
            const auto& a = face.points[0]; const auto& b = face.points[1]; const auto& c = face.points[2];
            // u は Sub から取得した u。後続の計算や参照に使う。 v は Sub から取得した v。後続の計算や参照に使う。
            const auto u = Sub(b, a), v = Sub(c, a);
            face.normal = { u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x };
            face.low = std::min(a.y, std::min(b.y, c.y));
            face.high = std::max(a.y, std::max(b.y, c.y));
            // minX は Cell から取得した 最小 X座標。後続の計算や参照に使う。
            const int minX = Cell(std::min(a.x, std::min(b.x, c.x)) - Radius);
            // maxX は Cell から取得した 最大 X座標。後続の計算や参照に使う。
            const int maxX = Cell(std::max(a.x, std::max(b.x, c.x)) + Radius);
            // minZ は Cell から取得した 最小 Z座標。後続の計算や参照に使う。
            const int minZ = Cell(std::min(a.z, std::min(b.z, c.z)) - Radius);
            // maxZ は Cell から取得した 最大 Z座標。後続の計算や参照に使う。
            const int maxZ = Cell(std::max(a.z, std::max(b.z, c.z)) + Radius);

            // 半径分広げた面の範囲に重なるX方向のセルを全て登録対象にする。
            for (int x = minX; x <= maxX; ++x)
                // 各X列のZ方向も同じように登録し、セル境界をまたぐ接触で面を見落とさないようにする。
                for (int z = minZ; z <= maxZ; ++z) m_cells[{ x, z }].push_back(index);
        }
    }

    // マップに設定されたボックスを向きと用途に応じた三角形へ変換し、既存の衝突面に追加する。
    void Collision::AddBoxes(const std::vector<NarakuMap::CollisionBox>& boxes)
    {
        // faces は 面一覧を保持し、SetFaces に渡すときに使う。
        auto faces = m_faces;

        // boxesの要素数分を順に処理する。各回で points[index]を更新する。face.pointsを更新する。
        for (const auto& box : boxes)
        {
            // points は 地点一覧の一覧。対応する要素を取り出すときや順番に処理するときに使う。
            std::array<Point, 8> points;
            // yaw は 水平角を保持し、cos に渡すときに使う。
            const float yaw = box.rotationYDegrees * 0.01745329252f;

            // indexが8未満の範囲を順に処理する。各回で points[index]を更新する。
            // index は インデックスを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int index = 0; index < 8; ++index)
            {
                // x は X座標を保持し、関連する処理で状態や値を参照するために使う。
                const float x = (index & 1 ? 0.5f : -0.5f) * box.sizeX;
                // z は Z座標を保持し、関連する処理で状態や値を参照するために使う。
                const float z = (index & 4 ? 0.5f : -0.5f) * box.sizeZ;
                points[index] = { box.centerX + x * std::cos(yaw) + z * std::sin(yaw),
                    box.centerY + (index & 2 ? 0.5f : -0.5f) * box.sizeY,
                    box.centerZ - x * std::sin(yaw) + z * std::cos(yaw) };
            }

            // quads は quadsを保持し、配列や一覧の参照位置を指定する。
            const int quads[][4] = { {2,6,7,3}, {0,1,5,4}, {0,2,3,1}, {4,5,7,6}, {0,4,6,2}, {1,3,7,5} };

            // sideが6未満の範囲を順に処理する。各回で face.pointsを更新する。face.floorを更新する。
            // side は sideを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (int side = 0; side < 6; ++side)
            {
                if ((box.role == NarakuMap::CollisionBoxRole::Floor && side != 0) ||
                    (box.role == NarakuMap::CollisionBoxRole::Ceiling && side != 1)) continue;
                // triangleが2未満の範囲を順に処理する。各回で face.pointsを更新する。face.floorを更新する。
                // triangle は triangleを現在の反復位置として保持し、その回で処理する要素の指定に使う。
                for (int triangle = 0; triangle < 2; ++triangle)
                {
                    // face は 面を作業値として保持し、処理中に更新する。
                    Face face;
                    face.points = { points[quads[side][0]], points[quads[side][triangle + 1]],
                        points[quads[side][triangle + 2]] };
                    face.floor = side == 0 && box.role != NarakuMap::CollisionBoxRole::Wall;
                    faces.push_back(face);
                }
            }
        }

        SetFaces(std::move(faces));
    }

    // Nearby(float x, float z) constを処理する。
    const std::vector<std::size_t>& Collision::Nearby(float x, float z) const
    {
        // empty は emptyを保持し、処理結果として呼び出し元へ返す。
        static const std::vector<std::size_t> empty;
        // found は find から取得した found。処理結果として呼び出し元に返す。
        const auto found = m_cells.find({ Cell(x), Cell(z) });
        return found == m_cells.end() ? empty : found->second;
    }

    // Candidate 件数を処理する。
    std::size_t Collision::CandidateCount(float x, float z) const { return Nearby(x, z).size(); }

    // 床を検索する。
    bool Collision::FindFloor(float x, float z, float maximumY, float& height) const
    {
        // found は foundのフラグ。条件分岐の切り替えに使う。
        bool found = false;

        // Nearby(x, z)の要素数分を順に処理する。各回で 高さを更新する。foundを更新する。
        for (auto index : Nearby(x, z))
        {
            const auto& face = m_faces[index];

            if (!face.floor || std::fabs(face.normal.y) < 0.000001f || !Contains(face, x, z)) continue;
            // y は HeightAt から取得した Y座標。後続処理を続けられるか判定するために使う。
            const float y = HeightAt(face, x, z);

            if (y <= maximumY && (!found || y > height)) { height = y; found = true; }
        }

        return found;
    }

    // 線分の周辺にある衝突面を集め最も近い交差までの距離を返す。
    float Collision::Raycast(Point from, Point to, float minimumDistance) const
    {
        return TraceSegment(from, to, minimumDistance, nullptr);
    }

    // 壁の傾きが必要な呼び出しには、最も近い交差面も返す。
    float Collision::TraceSegment(Point from, Point to, float minimumDistance, const Face** hitFace) const
    {
        // delta は Sub から取得した 差分。sqrt に渡すときに使う。
        const auto delta = Sub(to, from);
        // length は sqrt から取得した 長さ。後続処理を続けられるか判定するために使う。
        const float length = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);

        if (length <= 0) return 0;
        // candidates は candidatesの一覧。対応する要素を取り出すときや順番に処理するときに使う。
        std::set<std::size_t> candidates;

        // xがCell(std::max(from.x, to.x))以下の範囲を順に処理する。各回で insertを処理する。
        for (int x = Cell(std::min(from.x, to.x)); x <= Cell(std::max(from.x, to.x)); ++x)
            // zがCell(std::max(from.z, to.z))以下の範囲を順に処理する。各回で insertを処理する。
            for (int z = Cell(std::min(from.z, to.z)); z <= Cell(std::max(from.z, to.z)); ++z)
            {
                // found は find から取得した found。後続処理を続けられるか判定するために使う。
                const auto found = m_cells.find({x,z});

                if (found != m_cells.end()) candidates.insert(found->second.begin(), found->second.end());
            }
        const auto cross = [](Point a, Point b) -> Point
        { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; };
        const auto dot = [](Point a, Point b) { return a.x*b.x+a.y*b.y+a.z*b.z; };
        // nearest は nearestを保持し、処理結果として呼び出し元へ返す。
        float nearest = length;

        // candidatesの要素数分を順に処理する。各回で nearestを更新する。
        for (auto index : candidates)
        {
            const auto& face = m_faces[index];
            // edge1 は Sub から取得した edge1。dot に渡すときに使う。
            const auto edge1 = Sub(face.points[1], face.points[0]);
            // edge2 は Sub から取得した edge2。cross に渡すときに使う。
            const auto edge2 = Sub(face.points[2], face.points[0]);
            // p は cross から取得した p。dot に渡すときに使う。
            const auto p = cross(delta, edge2);
            // determinant は dot から取得した determinant。後続処理を続けられるか判定するために使う。
            const float determinant = dot(edge1, p);

            if (std::fabs(determinant) < 0.000001f) continue;
            // offset は Sub から取得した オフセット。dot に渡すときに使う。
            const auto offset = Sub(from, face.points[0]);
            // u は uを保持し、条件を満たすか判定するために使う。
            const float u = dot(offset, p) / determinant;

            if (u < 0 || u > 1) continue;
            // q は cross から取得した q。dot に渡すときに使う。
            const auto q = cross(offset, edge1);
            // v は vを保持し、条件を満たすか判定するために使う。
            const float v = dot(delta, q) / determinant;

            if (v < 0 || u + v > 1) continue;
            // t は 辺上の位置を表す補間係数。交点や判定対象に最も近い点を求める。
            const float t = dot(edge2, q) / determinant;
            // distance は 距離を保持し、条件を満たすか判定するために使う。
            const float distance = t * length;

            if (t >= 0 && t <= 1 && distance >= minimumDistance && distance <= nearest)
            {
                nearest = distance;

                if (hitFace) *hitFace = &face;
            }
        }

        return nearest;
    }

    bool Collision::FindClimbWall(Point from, Point toward, float reach, ClimbWall& wall) const
    {
        const Point end{from.x + toward.x * reach, from.y, from.z + toward.z * reach};
        const Face* face = nullptr;
        const float distance = TraceSegment(from, end, 0.01f, &face);

        if (!face || face->floor) return false;

        // ポリゴンの頂点順に関係なく、水平法線がプレイヤーを向くように揃える。
        const Point normal = face->normal;
        const float horizontal = std::hypot(normal.x, normal.z);

        if (horizontal < 0.000001f) return false;
        const float sign = normal.x * toward.x + normal.z * toward.z > 0.0f ? -1.0f : 1.0f;
        // slope は壁の手前に張り出す向きを負、奥へ寝る向きを正とした傾き。
        // 法線の長さで結果が変わらないよう、垂直成分を水平成分の長さで割る。
        const float slope = sign * normal.y / horizontal;

        // 垂直を180度とし、手前への張り出し30度まで許可する。緩斜面や天井は対象外。
        if (slope < -0.57736f || slope >= 1.0f) return false;
        wall.point = {from.x + toward.x * distance, from.y, from.z + toward.z * distance};
        wall.outward = {sign * normal.x / horizontal, 0.0f, sign * normal.z / horizontal};
        wall.clearance = Radius + 0.03f + std::fabs(slope) * Height * 0.5f;
        return true;
    }

    bool Collision::CanMoveClimber(Point from, Point to) const
    {
        // 足元と頭の移動経路を検査し、着地した地面と接触中の壁を横切らないようにする。
        const Point offset = Sub(to, from);
        const float length = std::sqrt(offset.x * offset.x + offset.y * offset.y + offset.z * offset.z);

        for (float height : {0.05f, Height * 0.5f, Height})
        {
            if (Raycast({from.x, from.y + height, from.z},
                {to.x, to.y + height, to.z}, 0.01f) < length - 0.001f) return false;
        }

        // 移動後の体の半径も確認して、中心線だけが通る狭い隙間に入るのを防ぐ。
        float x = to.x, z = to.z;
        Slide({to, 0.0f, false}, x, z);

        if (std::hypot(x - to.x, z - to.z) > 0.01f) return false;

        const float clearance = Height - 0.05f;
        return Raycast({to.x, to.y + 0.05f, to.z}, {to.x, to.y + Height, to.z}, 0.01f)
            >= clearance - 0.001f;
    }

    bool Collision::FindClimbLanding(Point feet, Point outward, Point& landing) const
    {
        // 壁側に一歩入った場所で、手が届く高さの支持面だけを候補にする。
        Point target{feet.x - outward.x * 0.95f, feet.y, feet.z - outward.z * 0.95f};

        if (!FindFloor(target.x, target.z, feet.y + 0.80f, target.y) || target.y < feet.y - 0.35f)
            return false;
        const Point raised{feet.x, std::max(feet.y, target.y) + 0.05f, feet.z};
        const Point across{target.x, raised.y, target.z};

        if (!CanMoveClimber(feet, raised) || !CanMoveClimber(raised, across) ||
            !CanMoveClimber(across, target)) return false;
        landing = target;
        return true;
    }

    // プレイヤーの上下方向に重なる面を調べ接触する辺から移動先を押し戻す。
    void Collision::Slide(const Body& body, float& x, float& z) const
    {
        // bottom は bottomを保持し、条件を満たすか判定するために使う。 top は topを保持し、条件を満たすか判定するために使う。
        const float bottom = body.feet.y + 0.04f, top = body.feet.y + Height;

        // Nearby(x, z)の要素数分を順に処理する。各回で polygonを更新する。距離を更新する。
        for (auto index : Nearby(x, z))
        {
            const auto& face = m_faces[index];

            if (face.high < bottom || face.low > top) continue;
            if (face.street && face.floor && body.grounded && face.low <= bottom + 0.4f) continue;
            if (face.floor && HeightAt(face, body.feet.x, body.feet.z) <= bottom) continue;
            // polygon は polygonを保持し、配列や一覧の参照位置を指定する。
            std::vector<Point> polygon(face.points.begin(), face.points.end());

            if (face.low < bottom) polygon = ClipHeight(polygon, bottom, 1);
            if (face.high > top) polygon = ClipHeight(polygon, top, -1);
            if (polygon.size() < 2) continue;
            // distance は 距離を保持し、条件を満たすか判定するために使う。 nearestX は nearest X座標を作業値として保持し、処理中に更新する。 nearestZ は nearest Z座標を作業値として保持し、処理中に更新する。
            float distance = std::numeric_limits<float>::max(), nearestX = x, nearestZ = z;

            // polygonの要素数分を順に処理する。各回で 距離を更新する。nearestXを更新する。
            // edge は edgeを現在の反復位置として保持し、その回で処理する要素の指定に使う。
            for (std::size_t edge = 0; edge < polygon.size(); ++edge)
            {
                const auto a = polygon[edge], b = polygon[(edge + 1) % polygon.size()];
                const float dx = b.x - a.x, dz = b.z - a.z;
                const float length2 = dx * dx + dz * dz;
                // t は 辺上の位置を表す補間係数。交点や判定対象に最も近い点を求める。
                const float t = length2 > 0 ? std::max(0.0f, std::min(1.0f, ((x - a.x) * dx + (z - a.z) * dz) / length2)) : 0;
                // qx は qxを保持し、hypot に渡すときに使う。 qz は qzを保持し、hypot に渡すときに使う。
                const float qx = a.x + t * dx, qz = a.z + t * dz;
                // d は hypot から取得した d。後続処理を続けられるか判定するために使う。
                const float d = std::hypot(x - qx, z - qz);

                if (d < distance) { distance = d; nearestX = qx; nearestZ = qz; }
            }

            if (distance >= Radius) continue;
            // nx は nxを保持し、条件を満たすか判定するために使う。 nz は nzを保持し、条件を満たすか判定するために使う。
            float nx = x - nearestX, nz = z - nearestZ;

            if (distance < 0.00001f || (body.feet.x - nearestX) * nx + (body.feet.z - nearestZ) * nz < 0)
            { nx = body.feet.x - nearestX; nz = body.feet.z - nearestZ; }
            // length は hypot から取得した 長さ。後続処理を続けられるか判定するために使う。
            const float length = std::hypot(nx, nz);

            if (length < 0.00001f) continue;
            x = nearestX + Radius * nx / length;
            z = nearestZ + Radius * nz / length;
        }
    }

    // 移動と重力を小刻みに適用し壁での押し戻しと天井および床への衝突を処理する。
    void Collision::Step(Body& body, float dx, float dz, float seconds) const
    {
        if (seconds <= 0) return;
        // count は 件数を保持し、関連する処理で状態や値を参照するために使う。
        const int count = std::max(1, std::max(static_cast<int>(std::ceil(seconds * 120)),
            static_cast<int>(std::ceil(std::hypot(dx, dz) / (Radius * 0.5f)))));
        // dt は 今回更新する時間幅。速度や秒単位の消費量をこの更新分に換算する。
        const float dt = seconds / count;

        // stepがcount未満の範囲を順に処理する。各回で プレイヤーの上下方向に重なる面を調べ接触する辺から移動先を押し戻す。body.velocityを更新する。
        // step は ステップを現在の反復位置として保持し、その回で処理する要素の指定に使う。
        for (int step = 0; step < count; ++step)
        {
            // x は X座標を保持し、条件を満たすか判定するために使う。 z は Z座標を保持し、条件を満たすか判定するために使う。
            float x = body.feet.x + dx / count, z = body.feet.z + dz / count;

            if (dx || dz) { Slide(body, x, z); Slide(body, x, z); }
            body.velocity = std::max(-50.0f, body.velocity - 9.8f * dt);
            // nextY は 次 Y座標を保持し、条件を満たすか判定するために使う。
            float nextY = body.feet.y + body.velocity * dt;

            if (nextY > body.feet.y)
            {
                // Nearby(x, z)の要素数分を順に処理する。各回で nextYを更新する。body.velocityを更新する。
                for (auto index : Nearby(x, z))
                {
                    const auto& face = m_faces[index];

                    if (std::fabs(face.normal.y) < 0.000001f || !Contains(face, x, z)) continue;
                    // ceiling は ceilingを保持し、条件を満たすか判定するために使う。
                    const float ceiling = HeightAt(face, x, z) - Height;

                    if (ceiling >= body.feet.y - 0.00001f && ceiling <= nextY)
                    { nextY = ceiling; body.velocity = 0; }
                }

                body.grounded = false;
            }
            else
            {
                // floor は lowest から取得した 床。FindFloor に渡すときに使う。
                float floor = std::numeric_limits<float>::lowest();
                // allowance は allowanceを保持し、FindFloor に渡すときに使う。
                const float allowance = body.grounded ? 0.45f : 0.00001f;
                body.grounded = FindFloor(x, z, body.feet.y + allowance, floor) && floor >= nextY - allowance;

                if (body.grounded) { nextY = floor; body.velocity = 0; }
            }

            body.feet = { x, nextY, z };
        }
    }
}
