#include "LocationalDamage.h"

#include <cmath>

namespace LocDamageNamespace {
    constexpr std::string_view PapyrusClass = "LDHitZones";

	namespace {
		// Papyrus arrays arrive through CommonLibSSE as std::vector copies. A None array, or an
		// array the script built with too few elements, becomes an empty/short vector here, and
		// indexing past its end is undefined behaviour (silent garbage or a crash). Validate first.
		bool checkArray(std::size_t actual, std::size_t expected, const char* name) {
			if (actual < expected) {
				SKSE::log::error("GetHitZone: array '{}' has {} element(s), expected at least {}", name, actual, expected);
				return false;
			}
			return true;
		}
	}

	// Half-angle, in degrees, subtended at the attacker by a lateral offset on the target.
	// Closer than the offset itself (or a non-positive distance) there is no meaningful angle;
	// return 90 so every lateral test fails and the hit resolves to chest/back.
	double lateralRange(double dispWidth, double dist) {
		const double offset = std::fabs(dispWidth);
		if (!(dist > offset)) {
			return 90.0;
		}
		return asin(offset / dist) * 180 / PI;
	}

	int armHitCalc(float facing, float headingAngle, double armRange) {
		if (std::fabs(facing) < 45) {
			if (headingAngle > armRange) {
				return rArm;
			}
			else if (headingAngle < -armRange) {
				return lArm;
			}
			else {
				return chest;
			}
		}
		else if (facing < -45 && facing > -135) {
			return lArm;
		}
		else if (facing > 45 && facing < 135) {
			return rArm;
		}
		else if (std::fabs(facing) >= 135) {
			if (headingAngle > armRange) {
				return lArm;
			}
			else if (headingAngle < -armRange) {
				return rArm;
			}
			else {
				return back;
			}
		}

		return back;
	}

	int shoulderhitCalc(bool powerAttack, float facing, float headingAngle, float shoulderRange, int weaponType) {
		if (std::fabs(facing) < 45) {
			// In front of the target
			if (headingAngle > shoulderRange) {
				return rShoulder;
			}
			if (headingAngle < -shoulderRange) {
				return lShoulder;
			}
			else if (weaponType != 7) {
				if (powerAttack && weaponType != 3 && weaponType != 4 && weaponType != 6) {
					return heart;
				}
				else {
					return chest;
				}
			}
			else {
				return heart;
			}

		}
		else if (facing < -45 && facing > -135) {
			return lShoulder;
		}
		else if (facing > 45 && facing < 135) {
			return rShoulder;
		}
		else if (std::fabs(facing) >= 135) {
			// Behind the target
			if (headingAngle > shoulderRange) {
				return lShoulder;
			}
			else if (headingAngle < -shoulderRange) {
				return rShoulder;
			}
			else {
				return back;
			}
		}
	    return 0;
	}

	uint32_t hitDetection(Dimensions d, Angles a, Positions p, Actions s) {
		double net_height = d.height;
		double net_height_me = d.heightMe;
		double dispWidth;
		double dispHeight;

		double shoulderRange;
		double armRange;
		double headZone;
		double neckZone;
		double shoulderZone;
		double chestZone;
		double groinZone;
		double legZone;

		double zHeight;

		if (s.isSneaking) {
			net_height = net_height * .75;
		}

		if (s.isSneakingMe || s.isRecoilingMe) {
			net_height_me = net_height_me * .75;
		}
		else if (s.isSprintingMe) {
			net_height_me = net_height_me - d.scaleMe * 5;
		}

		zHeight = p.zPos + net_height;

		// Y-AXIS ZONES (pitch thresholds, degrees, positive = aggressor looking down).
		// None of these depend on one another, so they are all computed up front; this lets the
		// trace line below report the full picture for every hit without changing any result.
		dispHeight = zHeight - (p.zPosMe + net_height_me * 0.900);
		headZone = atan(dispHeight / p.dist) * 180 / PI;

		dispHeight = zHeight - (p.zPosMe + net_height_me * 0.850);
		neckZone = atan(dispHeight / p.dist) * 180 / PI;

		dispHeight = zHeight - (p.zPosMe + net_height_me * 0.750);
		shoulderZone = atan(dispHeight / p.dist) * 180 / PI;

		dispHeight = zHeight - (p.zPosMe + net_height_me * 0.500);
		chestZone = atan(dispHeight / p.dist) * 180 / PI;

		dispHeight = zHeight - (p.zPosMe + net_height_me * 0.400);
		groinZone = atan(dispHeight / p.dist) * 180 / PI;

		dispHeight = zHeight - (p.zPosMe + net_height_me * 0.200);
		legZone = atan(dispHeight / p.dist) * 180 / PI;

		// X-AXIS ZONES (lateral aim tolerance, degrees)
		// The angle is subtended at the attacker by a lateral offset on the target, so the
		// denominator is the horizontal distance between the two actors. It used to be p.dx, the
		// signed world X delta, which made the tolerance depend on the compass direction of the
		// attack (a few degrees along world X, NaN along world Y).
		dispWidth = d.width - d.widthMe * .900;
		shoulderRange = lateralRange(dispWidth, p.dist);
		dispWidth = d.width - d.widthMe * .800;
		armRange = lateralRange(dispWidth, p.dist);

		if (!(p.dist > 0)) {
			SKSE::log::warn("hitDetection: dist={} is not positive; pitch thresholds are degenerate", p.dist);
		}
		uint32_t zone;

		if (a.ax < headZone) {
			// Head strike
			zone = head;
		}
		else if (a.ax < neckZone) {
			// Neck strike
			if (a.facing <= -135 || a.facing >= 135) {
				zone = nape;
			}
			else {
				zone = neck;
			}
		}
		else if (a.ax < shoulderZone) {
			// Shoulder strike
			zone = shoulderhitCalc(s.isPowerAttack, a.facing, a.headingAngle, shoulderRange, s.weaponType);
		}
		else if (a.ax < chestZone) {
			// Chest strike
			zone = armHitCalc(a.facing, a.headingAngle, armRange);
		}
		else if (a.ax < groinZone) {
			// Groin strike
			if (std::fabs(a.facing) < 45) {
				zone = groin;
			}
			else {
				zone = legs;
			}
		}
		else if (a.ax < legZone) {
			// Leg strike
			zone = legs;
		}
		else {
			// Feet strike
			zone = feet;
		}

		SKSE::log::trace(
			"hit zone={} | in: facing={} heading={} ax={} dist={} dx={} dy={} z={} zMe={} w={} wMe={} h={} hMe={} scale={} scaleMe={} "
			"sneak={} sneakMe={} sprintMe={} recoilMe={} power={} weapon={} | "
			"thresholds: head<{:.2f} neck<{:.2f} shoulder<{:.2f} chest<{:.2f} groin<{:.2f} legs<{:.2f} shoulderRange={:.2f} armRange={:.2f}",
			zone, a.facing, a.headingAngle, a.ax, p.dist, p.dx, p.dy, p.zPos, p.zPosMe, d.width, d.widthMe, d.height, d.heightMe,
			d.scale, d.scaleMe, s.isSneaking, s.isSneakingMe, s.isSprintingMe, s.isRecoilingMe, s.isPowerAttack, s.weaponType,
			headZone, neckZone, shoulderZone, chestZone, groinZone, legZone, shoulderRange, armRange);

		return zone;
	}

	uint32_t GetHitZone(RE::StaticFunctionTag*, std::vector<float> d, std::vector<float> a, std::vector<float> p, std::vector<uint32_t> s) {
		if (!checkArray(d.size(), 6, "d (dimensions)") ||
			!checkArray(a.size(), 3, "a (angles)") ||
			!checkArray(p.size(), 5, "p (positions)") ||
			!checkArray(s.size(), 6, "s (states)")) {
			return 0;
		}

		// Dimensions
        const auto scale = d[0];
        const auto scaleMe = d[1];
	    const auto width = d[2];
	    const auto widthMe = d[3];
	    const auto height = d[4];
	    const auto heightMe = d[5];

		// Angles
		const auto facing = a[0];
		const auto headingAngle = a[1];
		const auto ax = a[2];

		// Positions
		const auto dist = p[0];
		const auto dx = p[1];
		const auto dy = p[2];
		const auto zPos = p[3];
		const auto zPosMe = p[4];

		// States
		const auto isSneaking = s[0];
		const auto isSneakingMe = s[1];
		const auto isSprintingMe = s[2];
		const auto isRecoilingMe = s[3];
		const auto isPowerAttack = s[4];
		const auto weaponType = s[5];

		Dimensions dimensions(scale, scaleMe, width, widthMe, height, heightMe);
		Angles angles(facing, headingAngle, ax);
		Positions pos(dist, dx, dy, zPos, zPosMe);
		Actions actions(isSneaking, isSneakingMe, isSprintingMe, isRecoilingMe, isPowerAttack, weaponType);

		return hitDetection(dimensions, angles, pos, actions);
	}

	uint32_t ArmHitCalcSKSE(RE::StaticFunctionTag*, float facing, float headingAngle, float armRange) {
		return (uint32_t)armHitCalc(facing, headingAngle, armRange);
	}

    bool RegisterFuncs(RE::BSScript::IVirtualMachine* vm) {
	    vm->RegisterFunction("GetHitZone", PapyrusClass, LocDamageNamespace::GetHitZone);
	    vm->RegisterFunction("ArmHitCalcSKSE", PapyrusClass, LocDamageNamespace::ArmHitCalcSKSE);

	    return true;
	}
}
