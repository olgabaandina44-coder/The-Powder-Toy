#pragma once
#include <algorithm>
#include <cmath>
#include "common/String.h"

struct LabSettingsState
{
	bool showGrid1 = true;
	bool showGrid2 = true;
	bool fullRoomVacuum = false;

	int roomWidth = 612;
	int roomHeight = 384;

	// Sensor display units:
	int pressureUnit = 0; // 0=bar, 1=mmHg, 2=kPa
	int radUnit = 0;      // 0=mSv/h, 1=R/h, 2=CPM
	int o2Unit = 0;       // 0=%, 1=mmHg
	int humUnit = 0;      // 0=%, 1=g/m3
	int uvUnit = 0;       // 0=UVI, 1=mW/cm2
	int lightUnit = 0;    // 0=lm, 1=lx
	int voltUnit = 0;     // 0=V, 1=mV
	int magUnit = 0;      // 0=mT, 1=Gs

	// Parameter dynamic limits: "+-" (both), "+" (increase only), "-" (decrease only), "0" (locked)
	String tempMode = "+-";
	String pressureMode = "+-";
	String radMode = "+-";
	String o2Mode = "+-";
	String humMode = "+-";
	String uvMode = "+-";
	String lightMode = "+-";
	String voltMode = "+-";
	String magMode = "+-";
};

inline LabSettingsState &GetLabSettings()
{
	static LabSettingsState state;
	return state;
}

inline String SanitizeDynamicMode(const String &raw)
{
	bool hasPlus = raw.Contains("+");
	bool hasMinus = raw.Contains("-");
	if (hasPlus && hasMinus) return "+-";
	if (hasPlus) return "+";
	if (hasMinus) return "-";
	if (raw.Contains("0")) return "0";
	return "+-";
}

inline float ApplySensorDynamicRule(float currentVal, float &prevVal, bool &hasPrev, const String &mode)
{
	if (!hasPrev)
	{
		prevVal = currentVal;
		hasPrev = true;
		return currentVal;
	}
	if (mode == "+")
	{
		if (currentVal < prevVal) currentVal = prevVal;
	}
	else if (mode == "-")
	{
		if (currentVal > prevVal) currentVal = prevVal;
	}
	else if (mode == "0")
	{
		currentVal = prevVal;
	}
	prevVal = currentVal;
	return currentVal;
}
