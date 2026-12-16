#pragma once
#include "NarakuMapData.h"
#include <array>
#include <map>
#include <string>
#include <vector>

namespace NarakuTerrain
{
    struct Point { /* x は X方向の座標。XZ平面で衝突する位置を絞るために使う。 y は Y方向の座標。面の高さと落下の位置を表す。 z は Z方向の座標。XZ平面で衝突する位置を絞るために使う。 */ float x = 0, y = 0, z = 0; };
    struct Face
    {
        /// points は 面を構成する三つの頂点座標。外積から法線を求め、点の内外や線分との交差を判定する。
        std::array<Point, 3> points;
        /// normal は 三角形の法線。面の高さと傾斜を計算し、床として扱えるかを判定する。
        Point normal;
        /// low は 三角形のY座標の下端。プレイヤーと高さが重ならない面を除くために使う。 high は 三角形のY座標の上端。プレイヤーと高さが重ならない面を除くために使う。
        float low = 0, high = 0;
        /// floor は 面を床として使えるかを保持する。足元の支持面を検索するときに参照する。
        bool floor = false;
        /// street は 歩道に属する衝突面かを保持する。接地中に上り段差を許容するかの判定に使う。
        bool street = false;
    };
    struct Body
    {
        /// feet は 足元のワールド座標。床への着地と移動先の判定に使う。
        Point feet;
        /// velocity は 現在の鉛直速度。重力を積算し、次の足元の高さを求めるために使う。
        float velocity = 0;
        /// grounded は 足元に支持面があるかを保持する。重力で落下させるかやジャンプできるかの判断に使う。
        bool grounded = false;
    };
    struct ClimbWall
    {
        Point point;     // プレイヤーが手を掛ける面上の位置。
        Point outward;   // プレイヤー側を向く水平の法線。
        float clearance = 0.0f; // 張り出しを含めて全身が壁の外に立てる水平距離。
    };
    class Collision
    {
    public:
        /// @brief Load の条件を判定して結果を返す。
        bool Load(const char* path, std::string& error);
        /// @brief 面一覧を設定する。
        void SetFaces(std::vector<Face> faces);
        /// @brief Boxesを加える。
        void AddBoxes(const std::vector<NarakuMap::CollisionBox>& boxes);
        /// @brief 移動と重力を小刻みに適用し壁での押し戻しと天井および床への衝突を処理する。
        void Step(Body& body, float dx, float dz, float seconds) const;
        /// @brief 床を検索する。
        bool FindFloor(float x, float z, float maximumY, float& height) const;
        /// @brief 線分の周辺にある衝突面を集め最も近い交差までの距離を返す。
        float Raycast(Point from, Point to, float minimumDistance = 0.0f) const;
        /// @brief 最初に接触した面が昇降できる壁なら、手を掛ける位置と体の離隔を返す。
        bool FindClimbWall(Point from, Point toward, float reach, ClimbWall& wall) const;
        /// @brief 壁の上端から安全に歩行へ移れる床を探す。
        bool FindClimbLanding(Point feet, Point outward, Point& landing) const;
        /// @brief 登攀中に頭上や体が別の面にぶつからないか確認する。
        bool CanMoveClimber(Point from, Point to) const;
        /// @brief Candidate 件数を処理する。
        std::size_t CandidateCount(float x, float z) const;
        /// @brief & Faces() constを処理する。
        const std::vector<Face>& Faces() const { return m_faces; }
    private:
        float TraceSegment(Point from, Point to, float minimumDistance, const Face** hitFace) const;
        const std::vector<std::size_t>& Nearby(float x, float z) const;
        /// @brief プレイヤーの上下方向に重なる面を調べ接触する辺から移動先を押し戻す。
        void Slide(const Body& body, float& x, float& z) const;
        /// m_faces は 床と壁の判定に使う衝突面の一覧。セルが保持する番号から該当面を引く。
        std::vector<Face> m_faces;
        /// m_cells は XZのセル座標ごとに、その周辺に重なる面の番号を保持する。移動や床検索の候補を絞るために使う。
        std::map<std::pair<int, int>, std::vector<std::size_t>> m_cells;
    };
}
