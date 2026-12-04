#pragma once

#include <DirectXMath.h>
#include "Defines.h"

/** @brief Transfer シングルトン参照をローカル変数 `tran` として取り出す簡易マクロです。 */
#define TRAN_INS Transfer &tran = Transfer::GetInstance();
/** @brief `tran` を式として使いたい箇所向けのシングルトン参照取得マクロです。 */
#define TRAN_INS_Get Transfer &tran = Transfer::GetInstance();tran

/**
 * @brief シーン間・システム間で共有するゲーム状態と調整値を保持するシングルトンです。
 */
class Transfer
{
private:
	/// @brief Transfer のインスタンスを初期化する。
	Transfer() = default;
	/// @brief Transfer が破棄されるときに保持している状態を終了する。
	~Transfer() = default;

	/**
	 * @brief カメラの Eye / Look をまとめて扱う共有データです。
	 */
	struct CameraInfo
	{
		/** @brief カメラ位置です。 */
		DirectX::XMFLOAT3 eye;
		/** @brief 注視点です。 */
		DirectX::XMFLOAT3 look;
	};
	struct ObjectfromAtoB
	{
		DirectX::XMFLOAT3 A;
		DirectX::XMFLOAT3 Avel;
		DirectX::XMFLOAT3 AangVel;
		DirectX::XMFLOAT3 B;
		DirectX::XMFLOAT3 Bvel;
		DirectX::XMFLOAT3 BangVel;
	};
	struct PlayerInfo
	{
		/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 pos;
		/// size は サイズを保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 size;
		/// velocity は 速度を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 velocity;
		/// hp は HPを保持し、関連する処理で状態や値を参照するために使う。
		float hp = 0.0f;
		/// maxHp は 最大 HPを保持し、関連する処理で状態や値を参照するために使う。
		float maxHp = 0.0f;
		/// moveSpeed は 移動 速度を保持し、関連する処理で状態や値を参照するために使う。
		float moveSpeed = 0.0f;
		/// dashDistance は dash 距離を保持し、関連する処理で状態や値を参照するために使う。
		float dashDistance = 0.0f;
		/// dashCooldown は dashCooldownを保持し、更新時の経過や発動の可否を判定するために使う。
		float dashCooldown = 0.0f;
		/// dashDuration は dashDurationを保持し、更新時の経過や発動の可否を判定するために使う。
		float dashDuration = 0.0f;
		/// stageSize は ステージ サイズを保持し、処理対象の数や範囲を決めるために使う。
		float stageSize = 0.0f;
		/// color は 色を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 color;
		/// lcokColor は lcok 色を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT2 lcokColor;
	};
	struct EnemyInfo
	{
		/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 pos{ 0.0f, 0.0f, 0.0f };
		/// hp は HPを保持し、関連する処理で状態や値を参照するために使う。
		float hp = 0.0f;
		/// maxHp は 最大 HPを保持し、関連する処理で状態や値を参照するために使う。
		float maxHp = 0.0f;
		int state = -1;
		int type = -1;
		int exists = 0;
	};

	struct DiceInfo
	{
		/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 pos;
		/// size は サイズを保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 size;
		/// velocity は 速度を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 velocity;
		DirectX::XMFLOAT4 rot;
		/// color は 色を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 color;
		/// lcokColor は lcok 色を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT2 lcokColor;
		const float ground = 0.0f;
		// ここからtest用		   
		DirectX::XMFLOAT4X4 world;	// ワールド座標系
		DirectX::XMFLOAT4X4 obj;	// オブジェクト座標系
		DirectX::XMFLOAT3 virtualVelocity;	//仮想運動量
		int currentFaceNumber[MAX_DICE];	// 現在の表面ナンバー
		float underVel = 0.0f; // これ以下の運動量なら停止用変数
	};
	struct UIobj
	{
		/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT2 pos;
		/// size は サイズを保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT2 size;
		/// color は 色を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT4 color = { 1,1,1,1 };
	};
	struct UIInfo
	{
		UIobj role;
	};
	struct ModelInfo
	{
		/// subAngle は sub 角度を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 subAngle;
		/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 pos;
		/// size は サイズを保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 size;
		DirectX::XMFLOAT3 rotate;
	};
	struct ModelBodyInfo
	{
		/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 pos;
		/// size は サイズを保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 size;
		/// angle は 角度を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 angle;
		/// jointRightArmPos は joint Right Arm 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 jointRightArmPos;
		/// jointLeftArmPos は joint Left Arm 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 jointLeftArmPos;
		/// jointRightLegPos は joint Right Leg 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 jointRightLegPos;
		/// jointLeftLegPos は joint Left Leg 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 jointLeftLegPos;
	};
	struct ModelEditer
	{
		ModelInfo armRight1;
		ModelInfo armRight2;
		ModelInfo armLeft1;
		ModelInfo armLeft2;
		ModelInfo legRight1;
		ModelInfo legRight2;
		ModelInfo legLeft1;
		ModelInfo legLeft2;
		ModelBodyInfo body;
	};
	struct Tyabudai
	{
		/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 pos;
		/// size は サイズを保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 size;
		DirectX::XMFLOAT3 rotate;
	};
	struct Arrow
	{
		/// pos は 位置を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 pos;
		DirectX::XMFLOAT3 rotate;
		/// scale は 倍率を保持し、関連する処理で状態や値を参照するために使う。
		DirectX::XMFLOAT3 scale;
	};
	/**
	 * @brief 実行中に調整可能なゲームプレイ設定値です。
	 */
	struct GameplayTuning
	{
		// Stage / wave progression.
		/// enemyCount は 敵 件数を保持し、処理対象の数や範囲を決めるために使う。
		int enemyCount = 3;
		/// waveMax は wave 最大を保持し、関連する処理で状態や値を参照するために使う。
		int waveMax = 3;
		/// waveEnemyAddPerWave は wave 敵 Add Per Waveを保持し、関連する処理で状態や値を参照するために使う。
		int waveEnemyAddPerWave = 1;
		/// upgradeStepEasySmall は upgrade ステップ Easy Smallを保持し、関連する処理で状態や値を参照するために使う。
		int upgradeStepEasySmall = 1;
		/// upgradeStepEasyLarge は upgrade ステップ Easy Largeを保持し、関連する処理で状態や値を参照するために使う。
		int upgradeStepEasyLarge = 2;
		/// upgradeStepNormalSmall は upgrade ステップ 法線 Smallを保持し、関連する処理で状態や値を参照するために使う。
		int upgradeStepNormalSmall = 2;
		/// upgradeStepNormalLarge は upgrade ステップ 法線 Largeを保持し、関連する処理で状態や値を参照するために使う。
		int upgradeStepNormalLarge = 3;
		/// upgradeStepHardSmall は upgrade ステップ Hard Smallを保持し、関連する処理で状態や値を参照するために使う。
		int upgradeStepHardSmall = 3;
		/// upgradeStepHardLarge は upgrade ステップ Hard Largeを保持し、関連する処理で状態や値を参照するために使う。
		int upgradeStepHardLarge = 5;
		/// groundTileSize は ground Tile サイズを保持し、処理対象の数や範囲を決めるために使う。
		float groundTileSize = 1.0f;
		/// cameraIntroDuration は カメラ Intro Durationを保持し、更新時の経過や発動の可否を判定するために使う。
		float cameraIntroDuration = 1.20f;
		/// cameraIntroFocusDistance は カメラ Intro Focus 距離を保持し、関連する処理で状態や値を参照するために使う。
		float cameraIntroFocusDistance = 2.80f;

		// Player attack / combat feedback.
		/// attackWindup は 攻撃 Windupを保持し、関連する処理で状態や値を参照するために使う。
		float attackWindup = 0.04f;
		/// attackDuration は 攻撃 Durationを保持し、更新時の経過や発動の可否を判定するために使う。
		float attackDuration = 0.12f;
		/// attackRecovery は 攻撃 Recoveryを保持し、関連する処理で状態や値を参照するために使う。
		float attackRecovery = 0.10f;
		/// attackCooldown は 攻撃 Cooldownを保持し、更新時の経過や発動の可否を判定するために使う。
		float attackCooldown = 0.24f;
		/// skill1Cooldown は skill1Cooldownを保持し、更新時の経過や発動の可否を判定するために使う。
		float skill1Cooldown = 4.0f;
		/// skill2Cooldown は skill2Cooldownを保持し、更新時の経過や発動の可否を判定するために使う。
		float skill2Cooldown = 9.0f;
		/// screenShakeHitThreshold は screen Shake 命中 閾値を保持し、関連する処理で状態や値を参照するために使う。
		int screenShakeHitThreshold = 3;
		/// screenShakeDuration は screenShakeDurationを保持し、更新時の経過や発動の可否を判定するために使う。
		float screenShakeDuration = 0.18f;
		float screenShakeAmplitude = 0.20f;
		/// attackSweepDegrees は 攻撃 Sweep Degreesを保持し、関連する処理で状態や値を参照するために使う。
		float attackSweepDegrees = 120.0f;
		/// attackSweepRadiusScale は 攻撃 Sweep 半径 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float attackSweepRadiusScale = 1.25f;
		/// attackWidthScale は 攻撃 幅 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float attackWidthScale = 1.2f;
		/// attackDepthScale は 攻撃 深度 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float attackDepthScale = 1.0f;
		/// attackHitStop は 攻撃 命中 Stopを保持し、関連する処理で状態や値を参照するために使う。
		float attackHitStop = 0.05f;
		/// attackKnockback は 攻撃 Knockbackを保持し、関連する処理で状態や値を参照するために使う。
		float attackKnockback = 0.45f;
		/// attackHitFlash は 攻撃 命中 Flashを保持し、関連する処理で状態や値を参照するために使う。
		float attackHitFlash = 0.10f;
		/// attackTrailInterval は 攻撃 Trail Intervalを保持し、関連する処理で状態や値を参照するために使う。
		float attackTrailInterval = 0.02f;
		/// attackTrailLife は 攻撃 Trail Lifeを保持し、関連する処理で状態や値を参照するために使う。
		float attackTrailLife = 0.16f;
		/// attackTrailScale は 攻撃 Trail 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float attackTrailScale = 0.75f;
		/// playerDamageFlash は プレイヤー ダメージ Flashを保持し、関連する処理で状態や値を参照するために使う。
		float playerDamageFlash = 0.20f;
		/// playerDamageInvincible は プレイヤー ダメージ Invincibleを保持し、関連する処理で状態や値を参照するために使う。
		float playerDamageInvincible = 0.35f;
		/// playerDamageFlashScale は プレイヤー ダメージ Flash 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float playerDamageFlashScale = 1.65f;
		/// enemyDefeatFlash は 敵 Defeat Flashを保持し、関連する処理で状態や値を参照するために使う。
		float enemyDefeatFlash = 0.28f;
		/// enemyDefeatFlashScale は 敵 Defeat Flash 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float enemyDefeatFlashScale = 1.60f;

		// Audio / player-facing presentation.
		float volumeMaster = 1.0f;
		float volumeBgm = 0.7f;
		float volumeSe = 1.0f;
		/// directionMarkerAlpha は 方向 Marker Alphaを保持し、関連する処理で状態や値を参照するために使う。
		float directionMarkerAlpha = 0.92f;
		/// directionMarkerOverlapAlpha は 方向 Marker Overlap Alphaを保持し、関連する処理で状態や値を参照するために使う。
		float directionMarkerOverlapAlpha = 0.45f;

		// Boss UI / base stats.
		/// bossHpBarWidthRate は boss HP Bar 幅 Rateを保持し、関連する処理で状態や値を参照するために使う。
		float bossHpBarWidthRate = 0.42f;
		/// bossHpBarHeightRate は boss HP Bar 高さ Rateを保持し、関連する処理で状態や値を参照するために使う。
		float bossHpBarHeightRate = 0.045f;
		/// bossGuardBarOffsetX は boss Guard Bar オフセット X座標を保持し、関連する処理で状態や値を参照するために使う。
		float bossGuardBarOffsetX = 0.0f;
		/// bossGuardBarOffsetY は boss Guard Bar オフセット Y座標を保持し、関連する処理で状態や値を参照するために使う。
		float bossGuardBarOffsetY = 6.0f;
		/// bossGuardBarWidthRate は boss Guard Bar 幅 Rateを保持し、関連する処理で状態や値を参照するために使う。
		float bossGuardBarWidthRate = 0.42f;
		/// bossGuardBarHeightRate は boss Guard Bar 高さ Rateを保持し、関連する処理で状態や値を参照するために使う。
		float bossGuardBarHeightRate = 0.018f;
		/// bossSizeAreaScale は boss サイズ エリア 倍率を保持し、処理対象の数や範囲を決めるために使う。
		float bossSizeAreaScale = 6.0f;
		/// bossMaxHp は boss 最大 HPを保持し、関連する処理で状態や値を参照するために使う。
		int bossMaxHp = 180;
		/// bossAttackTelegraph は boss 攻撃 Telegraphを保持し、関連する処理で状態や値を参照するために使う。
		float bossAttackTelegraph = 1.0f;
		/// bossAttackJumpOutTime は boss 攻撃 Jump Out 時間を保持し、関連する処理で状態や値を参照するために使う。
		float bossAttackJumpOutTime = 0.5f;
		/// bossAttackDashDuration は boss 攻撃 Dash Durationを保持し、更新時の経過や発動の可否を判定するために使う。
		float bossAttackDashDuration = 0.35f;
		/// bossAttackCooldown は boss 攻撃 Cooldownを保持し、更新時の経過や発動の可否を判定するために使う。
		float bossAttackCooldown = 1.15f;
		/// bossAttackLanePlayerScale は boss 攻撃 Lane プレイヤー 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float bossAttackLanePlayerScale = 3.0f;
		/// bossAttackDamage は boss 攻撃 ダメージを保持し、関連する処理で状態や値を参照するために使う。
		float bossAttackDamage = 20.0f;
		/// bossAttackHitStop は boss 攻撃 命中 Stopを保持し、関連する処理で状態や値を参照するために使う。
		float bossAttackHitStop = 0.08f;
		/// bossHitShakeDuration は boss 命中 Shake Durationを保持し、更新時の経過や発動の可否を判定するために使う。
		float bossHitShakeDuration = 0.18f;
		/// bossHitShakeAmplitude は boss 命中 Shake Amplitudeを保持し、関連する処理で状態や値を参照するために使う。
		float bossHitShakeAmplitude = 0.23f;
		/// bossGuardInitialMax は boss Guard Initial 最大を保持し、関連する処理で状態や値を参照するために使う。
		float bossGuardInitialMax = 14.0f;
		/// bossGuardFinalMax は boss Guard Final 最大を保持し、関連する処理で状態や値を参照するために使う。
		float bossGuardFinalMax = 24.0f;
		/// bossGuardRecoverStep は boss Guard Recover ステップを保持し、関連する処理で状態や値を参照するために使う。
		float bossGuardRecoverStep = 2.0f;
		/// bossDamageScaleNormal は boss ダメージ 倍率 法線を保持し、関連する処理で状態や値を参照するために使う。
		float bossDamageScaleNormal = 0.20f;
		/// bossDamageScaleBroken は boss ダメージ 倍率 Brokenを保持し、関連する処理で状態や値を参照するために使う。
		float bossDamageScaleBroken = 2.20f;
		float bossBreakRecoverSec = 8.0f;

		// Boss attack tuning.
		float bossDashNarrowTelegraph = 1.0f;
		float bossDashWideTelegraph = 2.0f;
		/// bossDashWideWidthRate は boss Dash Wide 幅 Rateを保持し、関連する処理で状態や値を参照するために使う。
		float bossDashWideWidthRate = 0.50f;
		/// bossRandomRainCount は boss Random Rain 件数を保持し、処理対象の数や範囲を決めるために使う。
		int bossRandomRainCount = 5;
		float bossRandomRainTelegraph = 1.0f;
		/// bossRandomRainRadiusScale は boss Random Rain 半径 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float bossRandomRainRadiusScale = 1.6f;
		/// bossSummonMin は boss Summon 最小を保持し、関連する処理で状態や値を参照するために使う。
		int bossSummonMin = 5;
		/// bossSummonMax は boss Summon 最大を保持し、関連する処理で状態や値を参照するために使う。
		int bossSummonMax = 10;
		float bossSummonTelegraph = 1.0f;
		/// bossTrackingDropCount は boss Tracking Drop 件数を保持し、処理対象の数や範囲を決めるために使う。
		int bossTrackingDropCount = 5;
		float bossTrackingDropTelegraph = 1.0f;
		/// bossTrackingDropRadiusScale は boss Tracking Drop 半径 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float bossTrackingDropRadiusScale = 3.0f;
		float bossUltimateCrossTelegraph = 1.0f;
		/// bossUltimateCrossLaneScale は boss Ultimate Cross Lane 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float bossUltimateCrossLaneScale = 1.0f;
		/// bossUltimateStompCount は boss Ultimate Stomp 件数を保持し、処理対象の数や範囲を決めるために使う。
		int bossUltimateStompCount = 5;
		float bossUltimateStompTelegraph = 3.0f;
		float bossUltimateStompRepeatTelegraph = 3.0f;
		/// bossUltimateStompRadiusScale は boss Ultimate Stomp 半径 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float bossUltimateStompRadiusScale = 3.0f;
		float bossUltimateFieldTelegraph = 7.0f;
		/// bossUltimateFieldSafeScale は boss Ultimate Field Safe 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float bossUltimateFieldSafeScale = 2.0f;

		// Enemy behavior / projectile tuning.
		/// enemyAttackWindup は 敵 攻撃 Windupを保持し、関連する処理で状態や値を参照するために使う。
		float enemyAttackWindup = 0.55f;
		/// enemyAttackCooldown は 敵 攻撃 Cooldownを保持し、更新時の経過や発動の可否を判定するために使う。
		float enemyAttackCooldown = 1.00f;
		/// enemyAttackRangeMin は 敵 攻撃 範囲 最小を保持し、関連する処理で状態や値を参照するために使う。
		float enemyAttackRangeMin = 0.8f;
		/// enemyAttackRangeScale は 敵 攻撃 範囲 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float enemyAttackRangeScale = 1.35f;
		/// enemyAttackDamage は 敵 攻撃 ダメージを保持し、関連する処理で状態や値を参照するために使う。
		float enemyAttackDamage = 1.0f;
		/// enemyMoveSpeed は 敵 移動 速度を保持し、関連する処理で状態や値を参照するために使う。
		float enemyMoveSpeed = 1.2f;
		/// waveEnemyMoveSpeedAdd は wave 敵 移動 速度 Addを保持し、関連する処理で状態や値を参照するために使う。
		float waveEnemyMoveSpeedAdd = 0.15f;
		/// waveEnemyAttackDamageScalePerWave は wave 敵 攻撃 ダメージ 倍率 Per Waveを保持し、関連する処理で状態や値を参照するために使う。
		float waveEnemyAttackDamageScalePerWave = 0.20f;
		/// enemyProjectileSpeed は 敵 Projectile 速度を保持し、関連する処理で状態や値を参照するために使う。
		float enemyProjectileSpeed = 6.5f;
		/// enemyProjectileLife は 敵 Projectile Lifeを保持し、関連する処理で状態や値を参照するために使う。
		float enemyProjectileLife = 1.4f;
		/// enemyProjectileRadius は 敵 Projectile 半径を保持し、関連する処理で状態や値を参照するために使う。
		float enemyProjectileRadius = 0.22f;
		/// enemyProjectileDamageScale は 敵 Projectile ダメージ 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float enemyProjectileDamageScale = 0.85f;
		/// enemySeparationRadius は 敵 Separation 半径を保持し、関連する処理で状態や値を参照するために使う。
		float enemySeparationRadius = 1.1f;
		/// enemySeparationWeight は 敵 Separation Weightを保持し、関連する処理で状態や値を参照するために使う。
		float enemySeparationWeight = 0.8f;
		/// enemySeparationMaxOffset は 敵 Separation 最大 オフセットを保持し、関連する処理で状態や値を参照するために使う。
		float enemySeparationMaxOffset = 0.8f;
		/// enemySpawnRingScale は 敵 Spawn Ring 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float enemySpawnRingScale = 0.35f;
		/// enemySpawnJitterScale は 敵 Spawn Jitter 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float enemySpawnJitterScale = 0.10f;
		/// enemySpawnMinPlayerDist は 敵 Spawn 最小 プレイヤー Distを保持し、関連する処理で状態や値を参照するために使う。
		float enemySpawnMinPlayerDist = 1.5f;
		/// enemySpawnMinEnemyDist は 敵 Spawn 最小 敵 Distを保持し、関連する処理で状態や値を参照するために使う。
		float enemySpawnMinEnemyDist = 0.9f;

		// Push-out resolution tuning.
		float pushSlop = 0.01f;
		/// playerPushShare は プレイヤー Push Shareを保持し、関連する処理で状態や値を参照するために使う。
		float playerPushShare = 0.55f;
		/// enemyPushShare は 敵 Push Shareを保持し、関連する処理で状態や値を参照するために使う。
		float enemyPushShare = 0.45f;

		// Challenge stage tuning.
		/// challengeNoDamageDuration は challenge No ダメージ Durationを保持し、更新時の経過や発動の可否を判定するために使う。
		float challengeNoDamageDuration = 18.0f;
		/// challengeNoDamageAttackInterval は challenge No ダメージ 攻撃 Intervalを保持し、関連する処理で状態や値を参照するために使う。
		float challengeNoDamageAttackInterval = 1.10f;
		/// challengeNoDamageTelegraph は challenge No ダメージ Telegraphを保持し、関連する処理で状態や値を参照するために使う。
		float challengeNoDamageTelegraph = 0.90f;
		/// challengeNoDamageRadius は challenge No ダメージ 半径を保持し、関連する処理で状態や値を参照するために使う。
		float challengeNoDamageRadius = 1.20f;
		/// challengeNoDamageDamage は challenge No ダメージ ダメージを保持し、関連する処理で状態や値を参照するために使う。
		float challengeNoDamageDamage = 1.0f;
		/// challengeNoDamageBurstCount は challenge No ダメージ Burst 件数を保持し、処理対象の数や範囲を決めるために使う。
		int challengeNoDamageBurstCount = 2;
		/// challengeDefenseDuration は challengeDefenseDurationを保持し、更新時の経過や発動の可否を判定するために使う。
		float challengeDefenseDuration = 25.0f;
		/// challengeDefenseBeaconMaxHp は challenge Defense Beacon 最大 HPを保持し、関連する処理で状態や値を参照するために使う。
		float challengeDefenseBeaconMaxHp = 25.0f;
		/// challengeDefenseBeaconRadius は challenge Defense Beacon 半径を保持し、関連する処理で状態や値を参照するために使う。
		float challengeDefenseBeaconRadius = 0.90f;
		/// challengeDefenseBeaconContactDamage は challenge Defense Beacon Contact ダメージを保持し、関連する処理で状態や値を参照するために使う。
		float challengeDefenseBeaconContactDamage = 2.0f;
		float challengeDefenseSpawnInterval = 1.40f;
		/// challengeDefenseEnemyMoveSpeed は challenge Defense 敵 移動 速度を保持し、関連する処理で状態や値を参照するために使う。
		float challengeDefenseEnemyMoveSpeed = 0.32f;
		/// challengeDefenseSpeedHpBonusRate は challenge Defense 速度 HP Bonus Rateを保持し、関連する処理で状態や値を参照するために使う。
		float challengeDefenseSpeedHpBonusRate = 0.10f;
		/// challengeDefenseRangedHpBonusRate は challenge Defense Ranged HP Bonus Rateを保持し、関連する処理で状態や値を参照するために使う。
		float challengeDefenseRangedHpBonusRate = 0.30f;
		/// challengeDefenseTankHpBonusRate は challenge Defense Tank HP Bonus Rateを保持し、関連する処理で状態や値を参照するために使う。
		float challengeDefenseTankHpBonusRate = 0.50f;
		/// challengeDefenseEnemyCap は challenge Defense 敵 Capを保持し、関連する処理で状態や値を参照するために使う。
		int challengeDefenseEnemyCap = 8;
	};

	/**
	 * @brief デバッグ UI や監視表示に公開する実行時状態です。
	 */
	struct GameplayDebug
	{
		// Player attack runtime state.
		/// attackSwingId は 攻撃 Swing IDを保持し、関連する処理で状態や値を参照するために使う。
		int attackSwingId = 0;
		/// swingHitCount は swing 命中 件数を保持し、処理対象の数や範囲を決めるために使う。
		int swingHitCount = 0;
		/// attackActive は 攻撃 有効を保持し、関連する処理で状態や値を参照するために使う。
		int attackActive = 0;

		// Wave / difficulty state.
		/// currentWave は 現在 Waveを保持し、関連する処理で状態や値を参照するために使う。
		int currentWave = 1;
		/// maxWave は 最大 Waveを保持し、関連する処理で状態や値を参照するために使う。
		int maxWave = 1;
		/// enemiesAlive は 敵一覧 Aliveを保持し、関連する処理で状態や値を参照するために使う。
		int enemiesAlive = 0;
		/// enemiesTarget は 敵一覧 対象を保持し、関連する処理で状態や値を参照するために使う。
		int enemiesTarget = 0;
		int difficultyPreset = 1; // 0:Easy 1:Normal 2:Hard
		/// effectiveEnemyBaseCount は effective 敵 Base 件数を保持し、処理対象の数や範囲を決めるために使う。
		int effectiveEnemyBaseCount = 3;
		/// effectiveEnemyAddPerWave は effective 敵 Add Per Waveを保持し、関連する処理で状態や値を参照するために使う。
		int effectiveEnemyAddPerWave = 1;
		/// effectiveEnemyAttackDamage は effective 敵 攻撃 ダメージを保持し、関連する処理で状態や値を参照するために使う。
		float effectiveEnemyAttackDamage = 1.0f;
		/// playerAttackDamage は プレイヤー 攻撃 ダメージを保持し、関連する処理で状態や値を参照するために使う。
		int playerAttackDamage = 1;
		/// playerAttackCooldownScale は プレイヤー 攻撃 Cooldown 倍率を保持し、更新時の経過や発動の可否を判定するために使う。
		float playerAttackCooldownScale = 1.0f;
		/// playerEvadeCooldownScale は プレイヤー Evade Cooldown 倍率を保持し、更新時の経過や発動の可否を判定するために使う。
		float playerEvadeCooldownScale = 1.0f;
		/// cooldownRateAttack は cooldown Rate 攻撃を保持し、更新時の経過や発動の可否を判定するために使う。
		float cooldownRateAttack = 1.0f;
		/// cooldownRateEvade は cooldownRateEvadeを保持し、更新時の経過や発動の可否を判定するために使う。
		float cooldownRateEvade = 1.0f;
		/// cooldownRateSkill1 は cooldownRateSkill1を保持し、更新時の経過や発動の可否を判定するために使う。
		float cooldownRateSkill1 = 1.0f;
		/// cooldownRateSkill2 は cooldownRateSkill2を保持し、更新時の経過や発動の可否を判定するために使う。
		float cooldownRateSkill2 = 1.0f;
		/// playerEvading は プレイヤー Evadingを保持し、関連する処理で状態や値を参照するために使う。
		int playerEvading = 0;

		// Roguelike upgrade state.
		/// stageClearCount は ステージ Clear 件数を保持し、処理対象の数や範囲を決めるために使う。
		int stageClearCount = 0;
		/// attackPowerLevel は 攻撃 Power Levelを保持し、関連する処理で状態や値を参照するために使う。
		int attackPowerLevel = 0;
		/// attackSpeedLevel は 攻撃 速度 Levelを保持し、関連する処理で状態や値を参照するために使う。
		int attackSpeedLevel = 0;
		/// evadeCooldownLevel は evadeCooldownLevelを保持し、更新時の経過や発動の可否を判定するために使う。
		int evadeCooldownLevel = 0;
		/// lastUpgradeType は 末尾 Upgrade Typeを保持し、関連する処理で状態や値を参照するために使う。
		int lastUpgradeType = -1; // UpgradeType
		int upgradeSelectionPending = 0;
		int upgradeRerollRemain = 0;
		int upgradeOffer0 = -1;
		int upgradeOffer1 = -1;
		int upgradeOffer2 = -1;
		/// rewardSelectionIndex は 報酬 Selection インデックスを保持し、一覧から対象を特定するために使う。
		int rewardSelectionIndex = 0;

		// Run timer / boss request state.
		/// runElapsedSec は run 経過 Secを保持し、関連する処理で状態や値を参照するために使う。
		float runElapsedSec = 0.0f;
		float runRecordedSec = 0.0f;
		/// runTimerRunning は run タイマー Runningを保持し、更新時の経過や発動の可否を判定するために使う。
		int runTimerRunning = 0;
		int requestBossBattle = 0;
		/// bossBattleActive は boss Battle 有効を保持し、関連する処理で状態や値を参照するために使う。
		int bossBattleActive = 0;
		/// bossHp は boss HPを保持し、関連する処理で状態や値を参照するために使う。
		float bossHp = 0.0f;
		/// bossMaxHp は boss 最大 HPを保持し、関連する処理で状態や値を参照するために使う。
		float bossMaxHp = 0.0f;
		float bossGuard = 0.0f;
		/// bossGuardMax は boss Guard 最大を保持し、関連する処理で状態や値を参照するために使う。
		float bossGuardMax = 0.0f;
		int bossBroken = 0;
		/// bossHpEditRequest は boss HP Edit Requestを保持し、関連する処理で状態や値を参照するために使う。
		int bossHpEditRequest = 0;
		/// bossHpEditValue は boss HP Edit 値を保持し、関連する処理で状態や値を参照するために使う。
		int bossHpEditValue = 0;
		/// bossMaxHpEditValue は boss 最大 HP Edit 値を保持し、関連する処理で状態や値を参照するために使う。
		int bossMaxHpEditValue = 0;
		/// showBossResultTimer は show Boss 結果 タイマーを保持し、更新時の経過や発動の可否を判定するために使う。
		int showBossResultTimer = 0;
		/// cursorHoverTarget は cursor Hover 対象を保持し、関連する処理で状態や値を参照するために使う。
		char cursorHoverTarget[64] = "-";

		// Pause / title UI runtime state.
		/// pauseMenuOpen は pause Menu 開くを保持し、関連する処理で状態や値を参照するために使う。
		int pauseMenuOpen = 0;
		/// pauseTabIndex は pause Tab インデックスを保持し、一覧から対象を特定するために使う。
		int pauseTabIndex = 0;      // 0:Game 1:Upgrades 2:Settings
		int pauseMenuSelection = 0; // 0: Continue, 1: Option, 2: Title
		int pauseMenuRequest = 0;   // 0: None, 1: Continue, 2: Title, 3: Option
		/// pauseOptionOpen は pause Option 開くを保持し、関連する処理で状態や値を参照するために使う。
		int pauseOptionOpen = 0;
		int pauseOptionSelection = 0; // 0:Master 1:BGM 2:SE 3:Display 4:Back
		int pauseOptionRequestClose = 0;
		/// titleOptionOpen は title Option 開くを保持し、関連する処理で状態や値を参照するために使う。
		int titleOptionOpen = 0;
		int titleOptionSelection = 0; // 0:Master 1:BGM 2:SE 3:Display 4:KeyConfig 5:EffectDebug 6:Back
		int titleOptionRequestClose = 0;
		/// titleKeyConfigOpen は title キー Config 開くを保持し、関連する処理で状態や値を参照するために使う。
		int titleKeyConfigOpen = 0;
		/// titleKeyConfigRequestOpen は title キー Config Request 開くを保持し、関連する処理で状態や値を参照するために使う。
		int titleKeyConfigRequestOpen = 0;
		/// titleDifficultyOpen は title Difficulty 開くを保持し、関連する処理で状態や値を参照するために使う。
		int titleDifficultyOpen = 0;
		int titleDifficultySelection = 1; // 0:Easy 1:Normal 2:Hard
		/// titlePreparationOpen は title Preparation 開くを保持し、関連する処理で状態や値を参照するために使う。
		int titlePreparationOpen = 0;
		/// pauseMenuUiScale は pause Menu Ui 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float pauseMenuUiScale = 1.0f;
		/// pauseMenuFontScale は pause Menu Font 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float pauseMenuFontScale = 1.0f;
		/// pauseMenuButtonScale は pause Menu ボタン 倍率を保持し、関連する処理で状態や値を参照するために使う。
		float pauseMenuButtonScale = 1.0f;

		// Challenge runtime / debug state.
		int requestChallengeType = 0; // 0:None 1:NoDamage 2:Defense
		/// challengeActive は challenge 有効を保持し、関連する処理で状態や値を参照するために使う。
		int challengeActive = 0;
		int challengeType = 0;
		int challengeSuccess = 0;
		/// challengeRewardCount は challenge 報酬 件数を保持し、処理対象の数や範囲を決めるために使う。
		int challengeRewardCount = 0;
		/// challengeHitCount は challenge 命中 件数を保持し、処理対象の数や範囲を決めるために使う。
		int challengeHitCount = 0;
		/// challengeElapsedSec は challenge 経過 Secを保持し、関連する処理で状態や値を参照するために使う。
		float challengeElapsedSec = 0.0f;
		/// challengeDurationSec は challengeDurationSecを保持し、更新時の経過や発動の可否を判定するために使う。
		float challengeDurationSec = 0.0f;
		/// challengeBeaconHp は challenge Beacon HPを保持し、関連する処理で状態や値を参照するために使う。
		float challengeBeaconHp = 0.0f;
		/// challengeBeaconMaxHp は challenge Beacon 最大 HPを保持し、関連する処理で状態や値を参照するために使う。
		float challengeBeaconMaxHp = 0.0f;
		/// challengeReturnToGameAfterReward は challenge Return To ゲーム 変更後 報酬を保持し、関連する処理で状態や値を参照するために使う。
		int challengeReturnToGameAfterReward = 0;
	};

public:
	/**
	 * @brief ローグライク強化の進行状況と選択候補を保持します。
	 */
	struct RoguelikeUpgrade
	{
		/** @brief 各強化項目の最大レベルです。 */
		static const int kLevelMax = 5;
		/** @brief 同時提示する強化候補数です。 */
		static const int kOfferCount = 3;
		/** @brief 1 run 内で進行するステージ数です。 */
		static const int kRunStageCount = 28;
		/** @brief 新仕様で保持するスキルスロット数です。 */
		static const int kSkillSlotCount = 2;
		/** @brief 特性レベルの上限です。 */
		static const int kTraitLevelMax = 7;
		/** @brief 武器強化候補数です。 */
		static const int kWeaponUpgradeTypeCount = 5;
		/** @brief スキル強化候補数です。 */
		static const int kSkillEnhancementTypeCount = 5;
		/** @brief 通常ボス選出数です。 */
		static const int kRegularBossSlotCount = 3;

		/**
		 * @brief 強化候補の種類です。
		 */
		enum UpgradeType
		{
			UpgradeAttackPower = 0,
			UpgradeAttackSpeed = 1,
			UpgradeEvadeCooldown = 2,
			UpgradeAttackPowerLarge = 3,
			UpgradeAttackSpeedLarge = 4,
			UpgradeEvadeCooldownLarge = 5,
			UpgradeSkillShot = 6,
			UpgradeSkillNova = 7,
			UpgradeSkillOrbit = 8,
			UpgradeSkillShotRange = 9,
			UpgradeSkillShotPower = 10,
			UpgradeSkillShotCooldown = 11,
			UpgradeSkillNovaRange = 12,
			UpgradeSkillNovaPower = 13,
			UpgradeSkillNovaCooldown = 14,
			UpgradeSkillOrbitRange = 15,
			UpgradeSkillOrbitCooldown = 16,
			UpgradeSkillOrbitCount = 17,
			UpgradeTypeCount = 18
		};

		/**
		 * @brief 装備スロットへ入るスキル種別です。
		 */
		enum SkillType
		{
			SkillNone = 0,
			SkillShot = 1,
			SkillNova = 2,
			SkillOrbit = 3,
			SkillTypeCount = 4
		};

		/**
		 * @brief 現在進行中の報酬フェーズです。
		 */
		enum SelectionPhase
		{
			SelectionNone = 0,
			SelectionRewardSkill = 1,
			SelectionRewardTrait = 2,
			SelectionRewardTag = 3,
			SelectionRewardWeapon = 4,
			SelectionRewardArtifact = 5,
			SelectionShopTrait = 6,
			SelectionShopSkillChange = 7,
			SelectionShopSkillEnhance = 8,
			SelectionMixed = 9
		};

		/**
		 * @brief run マップ上のステージ種別です。
		 */
		enum StageType
		{
			StageCombat = 0,
			StageShop = 1,
			StageRest = 2,
			StageBoss = 3,
			StageFinalBoss = 4
		};

		/**
		 * @brief run マップ上の報酬カテゴリ種別です。
		 */
		enum RewardType
		{
			RewardUnknown = 0,
			RewardSkill = 1,
			RewardTrait = 2,
			RewardTag = 3,
			RewardWeapon = 4,
			RewardDice = 5,
			RewardArtifact = 6,
			RewardShop = 7,
			RewardRest = 8,
			RewardBoss = 9,
			RewardFinalBoss = 10
		};

		/**
		 * @brief 新仕様の武器種別です。
		 */
		enum WeaponType
		{
			WeaponBasic = 0,
			WeaponHeavy = 1,
			WeaponRapid = 2,
			WeaponRanged = 3,
			WeaponTypeCount = 4
		};

		/**
		 * @brief 新仕様の装備スキル種別です。
		 */
		enum ActionSkillType
		{
			ActionSkillNone = 0,
			ActionSkillWhirl = 1,
			ActionSkillRush = 2,
			ActionSkillAmbush = 3,
			ActionSkillChainThrow = 4,
			ActionSkillFireball = 5,
			ActionSkillBloodSlash = 6,
			ActionSkillTypeCount = 7
		};

		/**
		 * @brief 武器強化候補種別です。
		 */
		enum WeaponUpgradeType
		{
			WeaponUpgradeCooldownBurst = 0,
			WeaponUpgradeChainOnCrit = 1,
			WeaponUpgradeBloodOnCrit = 2,
			WeaponUpgradeFireOnCrit = 3,
			WeaponUpgradeCritNeedReduce = 4
		};

		/**
		 * @brief スキル強化候補種別です。
		 */
		enum SkillEnhancementType
		{
			SkillEnhanceCooldown = 0,
			SkillEnhanceWeapon = 1,
			SkillEnhanceChain = 2,
			SkillEnhanceBlood = 3,
			SkillEnhanceFire = 4
		};

		/**
		 * @brief 特性種別です。
		 */
		enum TraitType
		{
			TraitCooldown = 0,
			TraitWeapon = 1,
			TraitChain = 2,
			TraitBlood = 3,
			TraitFire = 4,
			TraitTypeCount = 5
		};

		/**
		 * @brief タグ解除対象の詳細タグです。
		 */
		enum TagType
		{
			TagCooldown = 0,
			TagWeapon = 1,
			TagChain = 2,
			TagBlood = 3,
			TagFire = 4,
			TagTypeCount = 5
		};

		/**
		 * @brief 魔道具種別です。
		 */
		enum ArtifactType
		{
			ArtifactBarbarianNecklace = 0,
			ArtifactGreatShieldCrest = 1,
			ArtifactGlassShoes = 2,
			ArtifactMagicPiggyBank = 3,
			ArtifactDiceBox = 4,
			ArtifactTypeCount = 5
		};

		/**
		 * @brief ボス系統です。通常ボスは 4 種から 3 体を抽選します。
		 */
		enum BossArchetype
		{
			BossHeavyMelee = 0,
			BossLightRanged = 1,
			BossBalancedMid = 2,
			BossSwiftDebuff = 3,
			BossFinalBarrage = 4,
			BossArchetypeCount = 5
		};

		/**
		 * @brief 報酬候補 1 件の種別です。
		 */
		enum OfferType
		{
			OfferNone = 0,
			OfferTrait = 1,
			OfferWeaponUpgrade = 2,
			OfferSkillEnhance = 3,
			OfferSkillChange = 4,
			OfferTagDisable = 5,
			OfferArtifact = 6
		};

		/** @brief packed offer の上位種別桁です。 */
		static const int kOfferTypeStride = 1000;
		/** @brief packed offer の主値桁です。 */
		static const int kOfferPrimaryStride = 100;

		/**
		 * @brief リザルトシーン中の進行モードです。
		 */
		enum IntermissionMode
		{
			IntermissionNone = 0,
			IntermissionMapSelect = 1,
			IntermissionShop = 2,
			IntermissionRest = 3
		};

		/** @brief クリア済みステージ数です。 */
		int stageClearCount = 0;
		/** @brief 攻撃力強化レベルです。 */
		int attackPowerLevel = 0;
		/** @brief 攻撃速度強化レベルです。 */
		int attackSpeedLevel = 0;
		/** @brief 回避クールタイム短縮レベルです。 */
		int evadeCooldownLevel = 0;
		/** @brief 最後に取得した候補です。旧 UpgradeType または packed offer を保持します。 */
		int lastUpgradeType = -1;
		/** @brief スキルスロット1に装備しているスキルです。 */
		int skillSlot1 = SkillNone;
		/** @brief スキルスロット2に装備しているスキルです。 */
		int skillSlot2 = SkillNone;
		/** @brief 遠距離スキルの攻撃範囲レベルです。 */
		int skillShotRangeLevel = 0;
		/** @brief 遠距離スキルの攻撃倍率レベルです。 */
		int skillShotPowerLevel = 0;
		/** @brief 遠距離スキルのクールタイム短縮レベルです。 */
		int skillShotCooldownLevel = 0;
		/** @brief 近接スキルの攻撃範囲レベルです。 */
		int skillNovaRangeLevel = 0;
		/** @brief 近接スキルの攻撃倍率レベルです。 */
		int skillNovaPowerLevel = 0;
		/** @brief 近接スキルのクールタイム短縮レベルです。 */
		int skillNovaCooldownLevel = 0;
		/** @brief 衛星スキルの攻撃範囲レベルです。 */
		int skillOrbitRangeLevel = 0;
		/** @brief 衛星スキルのクールタイム短縮レベルです。 */
		int skillOrbitCooldownLevel = 0;
		/** @brief 衛星スキルの生成数レベルです。 */
		int skillOrbitCountLevel = 0;
		/** @brief 1 ステージ進行ごとに獲得するリロールアイテム数です。 */
		int rerollMaxPerStage = 1;
		/** @brief 現在所持しているリロールアイテム数です。 */
		int rerollRemain = 0;
		/** @brief 強化選択待ちかどうかです。 */
		int selectionPending = 0;
		/** @brief 現在の報酬フェーズです。 */
		int selectionPhase = SelectionNone;
		/** @brief 現在の選択フローで残っている報酬回数です。 */
		int selectionRoundsRemaining = 0;
		/** @brief 現在提示中の報酬候補です。packed offer を保持します。 */
		int offers[kOfferCount] =
		{
			-1,
			-1,
			-1
		};
		/** @brief 現在進行中のステージ番号です。0 始まりです。 */
		int currentStageIndex = 0;
		/** @brief 現在進行中のステージ種別です。 */
		int currentStageType = StageCombat;
		/** @brief リザルトシーン中の進行モードです。 */
		int intermissionMode = IntermissionNone;
		/** @brief run マップ上の各ステージ種別です。 */
		int stageTypes[kRunStageCount] =
		{
			StageCombat, StageCombat, StageCombat, StageCombat, StageCombat, StageCombat, StageRest, StageBoss,
			StageCombat, StageCombat, StageCombat, StageCombat, StageCombat, StageCombat, StageRest, StageBoss,
			StageCombat, StageCombat, StageCombat, StageCombat, StageCombat, StageCombat, StageCombat, StageCombat,
			StageShop, StageRest, StageBoss, StageFinalBoss
		};
		/** @brief run マップ上の各ノード報酬カテゴリです。 */
		int stageRewardTypes[kRunStageCount] =
		{
			RewardSkill, RewardUnknown, RewardUnknown, RewardArtifact, RewardUnknown, RewardUnknown, RewardRest, RewardBoss,
			RewardSkill, RewardUnknown, RewardUnknown, RewardArtifact, RewardUnknown, RewardUnknown, RewardRest, RewardBoss,
			RewardSkill, RewardSkill, RewardUnknown, RewardUnknown, RewardUnknown, RewardUnknown, RewardUnknown, RewardUnknown,
			RewardShop, RewardRest, RewardBoss, RewardFinalBoss
		};
		/** @brief 各ノードが属するマップ番号です。1 始まりです。 */
		int stageMapNumbers[kRunStageCount] =
		{
			1, 1, 1, 1, 1, 1, 1, 1,
			2, 2, 2, 2, 2, 2, 2, 2,
			3, 3, 3, 3, 3, 3, 3, 3,
			3, 3, 3, 3
		};
		/** @brief 各ノードのステップ番号です。開始/休憩/ボスなどは 0 です。 */
		int stageStepNumbers[kRunStageCount] =
		{
			0, 1, 2, 3, 4, 5, 0, 0,
			0, 1, 2, 3, 4, 5, 0, 0,
			0, 0, 1, 2, 3, 4, 5, 6,
			0, 0, 0, 0
		};
		/** @brief 各ステージへ進む際に表示する候補数です。 */
		int stageOptionCounts[kRunStageCount] =
		{
			1, 2, 2, 1, 2, 2, 1, 1,
			1, 2, 2, 1, 2, 2, 1, 1,
			1, 1, 2, 2, 1, 1, 2, 2,
			1, 1, 1, 1
		};
		/** @brief 次に進むノードへ提示するカテゴリ候補です。 */
		int stageOptions[kRunStageCount][kOfferCount] =
		{
			{ RewardSkill, RewardUnknown, RewardUnknown },
			{ RewardTrait, RewardTag, RewardUnknown },
			{ RewardTrait, RewardWeapon, RewardUnknown },
			{ RewardArtifact, RewardUnknown, RewardUnknown },
			{ RewardTrait, RewardDice, RewardUnknown },
			{ RewardTrait, RewardWeapon, RewardUnknown },
			{ RewardRest, RewardUnknown, RewardUnknown },
			{ RewardBoss, RewardUnknown, RewardUnknown },
			{ RewardSkill, RewardUnknown, RewardUnknown },
			{ RewardTrait, RewardTag, RewardUnknown },
			{ RewardTrait, RewardWeapon, RewardUnknown },
			{ RewardArtifact, RewardUnknown, RewardUnknown },
			{ RewardTrait, RewardDice, RewardUnknown },
			{ RewardTrait, RewardWeapon, RewardUnknown },
			{ RewardRest, RewardUnknown, RewardUnknown },
			{ RewardBoss, RewardUnknown, RewardUnknown },
			{ RewardSkill, RewardUnknown, RewardUnknown },
			{ RewardSkill, RewardUnknown, RewardUnknown },
			{ RewardTrait, RewardTag, RewardUnknown },
			{ RewardTrait, RewardWeapon, RewardUnknown },
			{ RewardArtifact, RewardUnknown, RewardUnknown },
			{ RewardTrait, RewardWeapon, RewardUnknown },
			{ RewardTrait, RewardTag, RewardUnknown },
			{ RewardTrait, RewardWeapon, RewardUnknown },
			{ RewardShop, RewardUnknown, RewardUnknown },
			{ RewardRest, RewardUnknown, RewardUnknown },
			{ RewardBoss, RewardUnknown, RewardUnknown },
			{ RewardFinalBoss, RewardUnknown, RewardUnknown }
		};
		/** @brief 現在のショップ訪問で何回購入したかです。 */
		int shopPurchaseCount = 0;
		/** @brief 1 run 内で保持する復活回数上限です。 */
		int reviveMax = 1;
		/** @brief 現在残っている復活回数です。 */
		int reviveRemain = 1;
		/** @brief 新仕様で選択している武器種別です。 */
		int loadoutWeaponType = WeaponBasic;
		/** @brief 新仕様で選択している装備スキルです。 */
		int loadoutSkills[kSkillSlotCount] =
		{
			ActionSkillNone,
			ActionSkillNone
		};
		/** @brief 所持済み武器強化です。 */
		int weaponUpgradeOwned[kWeaponUpgradeTypeCount] = {};
		/** @brief スキルごとの所持強化です。 */
		int actionSkillEnhancements[ActionSkillTypeCount][kSkillEnhancementTypeCount] = {};
		/** @brief 特性強化マス由来の基礎特性レベルです。 */
		int traitNodeLevels[TraitTypeCount] = {};
		/** @brief 最終的に戦闘へ適用する特性レベルです。 */
		int traitLevels[TraitTypeCount] = {};
		/** @brief 解除したタグです。1 なら候補から除外します。 */
		int disabledTags[TagTypeCount] = {};
		/** @brief 所持魔道具です。1 なら取得済みです。 */
		int ownedArtifacts[ArtifactTypeCount] = {};
		/** @brief run 中に戦う通常ボス 3 体の順序です。 */
		int regularBossOrder[kRegularBossSlotCount] =
		{
			BossHeavyMelee,
			BossLightRanged,
			BossBalancedMid
		};
		/** @brief 最終ボス種別です。 */
		int finalBossType = BossFinalBarrage;
	};
	/**
	 * @brief 入力デバイスごとの論理割り当てです。
	 */
	struct InputConfig
	{
		// XInput button bit values mirrored locally to avoid exposing XInput headers here.
		enum XInputButton
		{
			XInputDPadUp = 0x0001,
			XInputDPadDown = 0x0002,
			XInputDPadLeft = 0x0004,
			XInputDPadRight = 0x0008,
			XInputStart = 0x0010,
			XInputBack = 0x0020,
			XInputLeftThumb = 0x0040,
			XInputRightThumb = 0x0080,
			XInputLeftShoulder = 0x0100,
			XInputRightShoulder = 0x0200,
			XInputA = 0x1000,
			XInputB = 0x2000,
			XInputX = 0x4000,
			XInputY = 0x8000
		};

		/// moveUp は 移動 Upを保持し、関連する処理で状態や値を参照するために使う。
		int moveUp = 'W';
		/// moveDown は 移動 Downを保持し、関連する処理で状態や値を参照するために使う。
		int moveDown = 'S';
		/// moveLeft は 移動 Leftを保持し、関連する処理で状態や値を参照するために使う。
		int moveLeft = 'A';
		/// moveRight は 移動 Rightを保持し、関連する処理で状態や値を参照するために使う。
		int moveRight = 'D';
		int dash = VK_SHIFT;
		/// attack は 攻撃を保持し、関連する処理で状態や値を参照するために使う。
		int attack = 'F';
		int skill1 = 'O';
		int skill2 = 'P';
		int reroll = 'R';
		int xinputConfirm = XInputA;
		int xinputDash = XInputA;
		/// xinputAttack は xinput 攻撃を保持し、関連する処理で状態や値を参照するために使う。
		int xinputAttack = XInputB;
		int xinputSkill1 = XInputY;
		int xinputSkill2 = XInputX;
		int xinputReroll = XInputY;
		int xinputTabPrev = XInputLeftShoulder;
		/// xinputTabNext は xinput Tab 次を保持し、関連する処理で状態や値を参照するために使う。
		int xinputTabNext = XInputRightShoulder;
		/// directInputConfirm は direct 入力 Confirmを保持し、関連する処理で状態や値を参照するために使う。
		int directInputConfirm = 0;
		/// directInputDash は direct 入力 Dashを保持し、関連する処理で状態や値を参照するために使う。
		int directInputDash = 0;
		/// directInputAttack は direct 入力 攻撃を保持し、関連する処理で状態や値を参照するために使う。
		int directInputAttack = 1;
		/// directInputSkill1 は direct 入力 Skill1を保持し、関連する処理で状態や値を参照するために使う。
		int directInputSkill1 = 3;
		/// directInputSkill2 は direct 入力 Skill2を保持し、関連する処理で状態や値を参照するために使う。
		int directInputSkill2 = 2;
		/// directInputReroll は direct 入力 Rerollを保持し、関連する処理で状態や値を参照するために使う。
		int directInputReroll = 3;
		/// directInputTabPrev は direct 入力 Tab Prevを保持し、関連する処理で状態や値を参照するために使う。
		int directInputTabPrev = 4;
		/// directInputTabNext は direct 入力 Tab 次を保持し、関連する処理で状態や値を参照するために使う。
		int directInputTabNext = 5;
	};
public:
	/**
	 * @brief Transfer の唯一のインスタンスを返します。
	 * @return シングルトンインスタンスへの参照です。
	 */
	static Transfer& GetInstance()
	{
		// instance は instanceを保持し、処理結果として呼び出し元へ返す。
		static Transfer instance;
		return instance;
	}

	/**
	 * @brief ゲームプレイ調整値を既定値へ戻します。
	 */
	void ResetGameplayTuningToDefault();

	/**
	 * @brief ローグライク強化状態を初期値へ戻します。
	 */
	void ResetRoguelikeUpgrade();

	/**
	 * @brief 装備・強化状態から派生特性レベルを再計算します。
	 */
	void RebuildDerivedTraitLevels();

	/**
	 * @brief キーコンフィグを既定値へ戻します。
	 */
	void ResetInputConfigToDefault();

	/**
	 * @brief 難易度プリセットに応じて基準調整値を設定します。
	 * @param preset 0:Easy 1:Normal 2:Hard の難易度です。
	 */
	void ApplyDifficultyPreset(int preset);

	/**
	 * @brief ステージクリア時の強化を自動適用します。
	 */
	void ApplyStageClearUpgrade();

	/**
	 * @brief 三択強化候補の生成を開始します。
	 */
	void BeginUpgradeSelection();

	/**
	 * @brief 現在進行中ノードの報酬カテゴリに応じた報酬処理を開始します。
	 */
	void BeginCurrentStageRewardSelection();

	/**
	 * @brief 挑戦ステージ用の混合報酬選択を開始します。
	 * @param rewardCount 付与する報酬回数です。
	 */
	void BeginChallengeRewardSelection(int rewardCount);

	/**
	 * @brief 現在の強化候補を再抽選します。
	 * @return 再抽選に成功した場合は true です。
	 */
	bool RerollUpgradeSelection();

	/**
	 * @brief 報酬フェーズを次段階へ進めます。
	 * @return フェーズ遷移または終了処理を行えた場合は true です。
	 */
	bool AdvanceUpgradeSelectionPhase();

	/**
	 * @brief 指定した候補番号の強化を適用します。
	 * @param offerIndex 選択した候補の添字です。
	 * @return 適用に成功した場合は true です。
	 */
	bool ApplyUpgradeSelection(int offerIndex);

	/**
	 * @brief 現在の報酬状態を正規化し、必要なら次フェーズ候補を生成します。
	 * @return 強化選択待ち状態なら true です。
	 */
	bool RefreshUpgradeSelectionState();

	/**
	 * @brief 現在フェーズに有効な候補があるか返します。
	 * @return 1件以上候補があれば true です。
	 */
	bool HasAnyUpgradeOffer() const;

	/**
	 * @brief 強化選択状態を終了し、候補と選択位置を初期化します。
	 */
	void FinishUpgradeSelection();

	/**
	 * @brief run マップ上の総ステージ数を返します。
	 * @return 固定 8 ステージです。
	 */
	int GetRunStageCount() const;

	/**
	 * @brief 指定番号のステージ種別を返します。
	 * @param stageIndex 0 始まりのステージ番号です。
	 * @return StageType の値です。
	 */
	int GetRunStageTypeAt(int stageIndex) const;

	/**
	 * @brief 現在進行中のステージ種別を返します。
	 * @return StageType の値です。
	 */
	int GetCurrentRunStageType() const;

	/**
	 * @brief 指定番号のステージ報酬カテゴリを返します。
	 * @param stageIndex 0 始まりのステージ番号です。
	 * @return RewardType の値です。
	 */
	int GetRunRewardTypeAt(int stageIndex) const;

	/**
	 * @brief 現在進行中のステージ報酬カテゴリを返します。
	 * @return RewardType の値です。
	 */
	int GetCurrentRunRewardType() const;

	/**
	 * @brief 指定番号のステージが属するマップ番号を返します。
	 * @param stageIndex 0 始まりのステージ番号です。
	 * @return 1 始まりのマップ番号です。
	 */
	int GetRunStageMapNumberAt(int stageIndex) const;

	/**
	 * @brief 指定番号のステージに対応するステップ番号を返します。
	 * @param stageIndex 0 始まりのステージ番号です。
	 * @return ステップ番号です。非ステップノードは 0 です。
	 */
	int GetRunStageStepNumberAt(int stageIndex) const;

	/**
	 * @brief 指定ステージへ進む際に表示する候補数を返します。
	 * @param stageIndex 0 始まりのステージ番号です。
	 * @return 1 から 3 の候補数です。
	 */
	int GetRunStageOptionCount(int stageIndex) const;

	/**
	 * @brief 次ステージ選択へ進行します。
	 * @return 次ステージ選択を開始できた場合は true です。
	 */
	bool BeginNextStageSelection();

	/**
	 * @brief 次ステージ候補から 1 つ選択して進行します。
	 * @param optionIndex 選択した候補番号です。
	 * @return 進行に成功した場合は true です。
	 */
	bool SelectNextStage(int optionIndex);

	/**
	 * @brief 現在の非戦闘ステージを終了し、次の進行へ移ります。
	 * @return 次の進行へ移れた場合は true です。
	 */
	bool ContinueFromCurrentNonCombatStage();

	/**
	 * @brief 指定ノードへ提示する報酬カテゴリ候補を返します。
	 * @param stageIndex 0 始まりのステージ番号です。
	 * @param optionIndex 候補番号です。
	 * @return RewardType の値です。
	 */
	int GetRunStageOptionRewardType(int stageIndex, int optionIndex) const;

	/**
	 * @brief ショップの現在購入コストを返します。
	 * @return 次の購入に必要なリロールアイテム数です。
	 */
	int GetCurrentShopCost() const;

	/**
	 * @brief プレイヤー HP を最大 HP 基準の割合で回復します。
	 * @param ratio 最大 HP に対する回復割合です。
	 */
	void HealPlayerByRatio(float ratio);

	/**
	 * @brief 残り復活回数を消費してプレイヤーを全回復復活させます。
	 * @return 復活に成功した場合は true です。
	 */
	bool TryConsumePlayerRevive();

	/**
	 * @brief ステージ進行報酬としてリロールアイテムを加算します。
	 */
	void GrantStageProgressRerollItems();

	/**
	 * @brief 指定フェーズ向けの候補を生成します。
	 * @param selectionPhase SelectionPhase の値です。
	 * @param offers 候補出力先です。
	 * @return 1 件以上候補がある場合は true です。
	 */
	bool GenerateOffersForSelectionPhase(int selectionPhase, int offers[RoguelikeUpgrade::kOfferCount]) const;

	/**
	 * @brief 指定強化を即時適用します。
	 * @param upgradeType UpgradeType の値です。
	 * @return 適用に成功した場合は true です。
	 */
	bool ApplyUpgradeTypeImmediate(int upgradeType);

	/**
	 * @brief ショップ系処理向けに、指定カテゴリの強化選択画面を開始します。
	 * @param selectionPhase SelectionPhase の値です。
	 * @param cost 消費するリロールアイテム数です。
	 * @return 購入処理と選択開始に成功した場合は true です。
	 */
	bool PurchaseRandomUpgrade(int selectionPhase, int cost);

	/**
	 * @brief 難易度値を有効範囲へ丸めます。
	 * @param preset 補正対象の難易度値です。
	 * @return 0 から 2 に丸めた難易度値です。
	 */
	int NormalizeDifficultyPreset(int preset) const;

	/**
	 * @brief 強化レベルを有効範囲へ丸めます。
	 * @param level 補正対象レベルです。
	 * @return 0 から最大値に丸めたレベルです。
	 */
	int ClampUpgradeLevel(int level) const;

	/**
	 * @brief 強化レベル上限を返します。
	 * @return 強化レベル上限です。
	 */
	int GetUpgradeLevelMax() const;

	/**
	 * @brief スキル強化レベル上限を返します。
	 * @return スキル強化レベル上限です。
	 */
	int GetSkillUpgradeLevelMax() const;

	/**
	 * @brief 強化種別と難易度から増加段階数を返します。
	 * @param upgradeType 強化種別です。
	 * @param difficultyPreset 難易度です。
	 * @return 該当強化の増加量です。
	 */
	int GetUpgradeStepForType(int upgradeType, int difficultyPreset) const;

	/**
	 * @brief 全強化レベル合計を返します。
	 * @return 攻撃力、攻撃速度、回避短縮の合計レベルです。
	 */
	int GetTotalUpgradeLevels() const;

	/**
	 * @brief 攻撃力レベルから実ダメージ値を返します。
	 * @param level 攻撃力レベルです。
	 * @return 実ダメージ値です。
	 */
	int GetPlayerAttackDamageByLevel(int level) const;

	/**
	 * @brief 攻撃速度レベルから攻撃クールタイム倍率を返します。
	 * @param level 攻撃速度レベルです。
	 * @return 攻撃クールタイム倍率です。
	 */
	float GetAttackCooldownScaleByLevel(int level) const;

	/**
	 * @brief 回避強化レベルから回避クールタイム倍率を返します。
	 * @param level 回避強化レベルです。
	 * @return 回避クールタイム倍率です。
	 */
	float GetEvadeCooldownScaleByLevel(int level) const;

	/**
	 * @brief スキル攻撃範囲レベルから範囲倍率を返します。
	 * @param level スキル攻撃範囲レベルです。
	 * @return 1.0 から 3.0 の範囲倍率です。
	 */
	float GetSkillRangeScaleByLevel(int level) const;

	/**
	 * @brief スキル攻撃倍率レベルから倍率を返します。
	 * @param level スキル攻撃倍率レベルです。
	 * @return 1.0 から 2.0 の倍率です。
	 */
	float GetSkillDamageScaleByLevel(int level) const;

	/**
	 * @brief 衛星生成数レベルから追加ダメージ倍率を返します。
	 * @param level 衛星生成数レベルです。
	 * @return 1.0 から 1.5 の倍率です。
	 */
	float GetOrbitDamageScaleByCountLevel(int level) const;

	/**
	 * @brief スキルCT短縮レベルから減少秒数を返します。
	 * @param level スキルCT短縮レベルです。
	 * @return 0.0 から 4.0 秒の減少量です。
	 */
	float GetSkillCooldownReductionByLevel(int level) const;

	/**
	 * @brief 衛星生成数レベルから生成数を返します。
	 * @param level 衛星生成数レベルです。
	 * @return 1 から 6 の生成数です。
	 */
	int GetOrbitCountByLevel(int level) const;

	/**
	 * @brief 強化進行度から通常敵 HP 補正倍率を返します。
	 * @return 敵 HP 倍率です。
	 */
	float GetEnemyHpScaleByUpgradeProgress() const;

	/**
	 * @brief 強化進行度からボス HP 補正倍率を返します。
	 * @return ボス HP 倍率です。
	 */
	float GetBossHpScaleByUpgradeProgress() const;

	/**
	 * @brief 強化進行度から通常敵攻撃補正倍率を返します。
	 * @return 敵攻撃倍率です。
	 */
	float GetEnemyAttackScaleByUpgradeProgress() const;

	/**
	 * @brief 難易度から通常敵 HP 補正倍率を返します。
	 * @param preset 難易度です。
	 * @return 通常敵 HP 倍率です。
	 */
	float GetEnemyHpScaleByDifficulty(int preset) const;

	/**
	 * @brief 難易度からボス HP 補正倍率を返します。
	 * @param preset 難易度です。
	 * @return ボス HP 倍率です。
	 */
	float GetBossHpScaleByDifficulty(int preset) const;

	/**
	 * @brief 難易度からボス行動頻度補正倍率を返します。
	 * @param preset 難易度です。
	 * @return ボスクールタイム倍率です。
	 */
	float GetBossCooldownScaleByDifficulty(int preset) const;

	/**
	 * @brief 調整値設定ファイルを読み込みます。
	 * @param path 読込元パスです。nullptr の場合は既定パスです。
	 * @return 読み込みに成功した場合は true です。
	 */
	bool LoadGameplayTuning(const char* path = nullptr);

	/**
	 * @brief 調整値設定ファイルを保存します。
	 * @param path 保存先パスです。nullptr の場合は既定パスです。
	 * @return 保存に成功した場合は true です。
	 */
	bool SaveGameplayTuning(const char* path = nullptr) const;

	/**
	 * @brief 既定の調整値設定ファイルパスを返します。
	 * @return 調整値設定ファイルパスです。
	 */
	const char* GetGameplayTuningPath() const;
public:
	/// player は プレイヤーを保持し、関連する処理で状態や値を参照するために使う。
	PlayerInfo player;
	/// enemy は 敵を保持し、関連する処理で状態や値を参照するために使う。
	EnemyInfo enemy;
	DiceInfo dice;
	/// camera は カメラを保持し、関連する処理で状態や値を参照するために使う。
	CameraInfo camera{ { 0.0f, 6.0f, -6.0f },{ 0.0f, 0.0f, 0.0f } };
	/** @brief ゲーム用カメラの初期値・保存値です。 */
	CameraInfo cameraGame{ { 0.0f, 6.0f, -6.0f },{ 0.0f, 0.0f, 0.0f } };
	/** @brief デバッグ用カメラの初期値・保存値です。 */
	CameraInfo cameraDebug{ { 0.0f, 10.0f, 0.001f },{ 0.0f, 0.0f, 0.0f } };
	/** @brief 現在のカメラモードです。 */
	int cameraMode = 0;
	ObjectfromAtoB obj;
	UIInfo diceui;
	/// mousePos は mouse 位置を保持し、関連する処理で状態や値を参照するために使う。
	DirectX::XMFLOAT2 mousePos;
	UIobj yukari;
	UIobj fuki;
	Tyabudai tyabu;
	Tyabudai tyawan;
	ModelEditer modelediter;
	Arrow arrow;
	/** @brief 実行中に変更可能なゲームプレイ調整値です。 */
	GameplayTuning gameplay;
	/** @brief デバッグ UI へ公開する実行時状態です。 */
	GameplayDebug gameplayDebug;
	/** @brief ローグライク強化の進行状況です。 */
	RoguelikeUpgrade roguelike;
	/** @brief 実行中に変更可能な入力割り当てです。 */
	InputConfig input;
};
