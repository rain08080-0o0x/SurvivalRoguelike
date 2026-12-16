#pragma once

/// @brief EaseOutBounceを処理する。
static float EaseOutBounce(float t)
{
	// n1 は n1を保持し、処理結果として呼び出し元へ返す。
	const float n1 = 7.5625f;
	// d1 は d1を保持し、条件を満たすか判定するために使う。
	const float d1 = 2.75f;

	if (t < 1 / d1) {
		return n1 * t * t;
	}
	else if (t < 2 / d1) {
		return n1 * (t -= 1.5f / d1) * t + 0.75f;
	}
	else if (t < 2.5f / d1) {
		return n1 * (t -= 2.25f / d1) * t + 0.9375f;
	}
	else {
		return n1 * (t -= 2.625f / d1) * t + 0.984375f;
	}
}