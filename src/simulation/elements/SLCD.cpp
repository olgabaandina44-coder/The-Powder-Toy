#include "simulation/ElementCommon.h"

void Element::Element_SLCD()
{
	Identifier = "DEFAULT_PT_SLCD";
	Name = "SLCD";
	Colour = 0xB8E2F8_rgb;
	MenuVisible = 1;
	MenuSection = SC_POWDERS;
	Enabled = 1;

	Advection = 0.85f;
	AirDrag = 0.02f * CFDS;
	AirLoss = 0.96f;
	Loss = 0.80f;
	Collision = 0.0f;
	Gravity = 0.02f;
	Diffusion = 0.15f;
	HotAir = 0.000f * CFDS;
	Falldown = 1;

	Flammable = 0;
	Explosive = 0;
	Meltable = 0;
	Hardness = 5;

	Weight = 2;

	HeatConduct = 0;
	Description = "Silica Aerogel Dust. Nanoporous SiO2 powder; sinters back into ARGL at 1100C, or collapses into dense glass (GLAS) under extreme pressure.";

	Properties = TYPE_PART | PROP_NEUTPASS;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = 30.0f;
	HighPressureTransition = PT_GLAS;
	LowTemperature = ITL;
	LowTemperatureTransition = NT;
	HighTemperature = 1373.15f;
	HighTemperatureTransition = PT_ARGL;
}
