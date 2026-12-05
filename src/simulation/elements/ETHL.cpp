#include "simulation/ElementCommon.h"

void Element::Element_ETHL()
{
	Identifier = "DEFAULT_PT_ETHL";
	Name = "ETHL";
	Colour = 0xD8F0FF_rgb;
	MenuVisible = 1;
	MenuSection = SC_LIQUID;
	Enabled = 1;

	Advection = 0.6f;
	AirDrag = 0.01f * CFDS;
	AirLoss = 0.98f;
	Loss = 0.95f;
	Collision = 0.0f;
	Gravity = 0.1f;
	Diffusion = 0.00f;
	HotAir = 0.000f * CFDS;
	Falldown = 2;

	Flammable = 85;
	Explosive = 0;
	Meltable = 0;
	Hardness = 20;

	Weight = 24;

	HeatConduct = 35;
	Description = "Ethanol (C2H5OH). Flammable laboratory alcohol (0.789 g/cm3); freezes at -114.1C, boils at +78.4C.";

	Properties = TYPE_LIQUID;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = IPH;
	HighPressureTransition = NT;
	LowTemperature = 159.05f;
	LowTemperatureTransition = PT_ICEI;
	HighTemperature = 351.52f;
	HighTemperatureTransition = PT_GAS;
}
