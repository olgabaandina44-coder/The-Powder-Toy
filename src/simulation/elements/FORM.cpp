#include "simulation/ElementCommon.h"

void Element::Element_FORM()
{
	Identifier = "DEFAULT_PT_FORM";
	Name = "FORM";
	Colour = 0xB5D8EB_rgb;
	MenuVisible = 1;
	MenuSection = SC_LIQUID;
	Enabled = 1;

	Advection = 0.55f;
	AirDrag = 0.01f * CFDS;
	AirLoss = 0.98f;
	Loss = 0.95f;
	Collision = 0.0f;
	Gravity = 0.1f;
	Diffusion = 0.00f;
	HotAir = 0.000f * CFDS;
	Falldown = 2;

	Flammable = 20;
	Explosive = 0;
	Meltable = 0;
	Hardness = 20;

	Weight = 31;

	HeatConduct = 38;
	Description = "Formalin. Aqueous formaldehyde solution (1.09 g/cm3); freezes at -15C, boils at +96C.";

	Properties = TYPE_LIQUID | PROP_CONDUCTS | PROP_LIFE_DEC;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = IPH;
	HighPressureTransition = NT;
	LowTemperature = 258.15f;
	LowTemperatureTransition = PT_ICEI;
	HighTemperature = 369.15f;
	HighTemperatureTransition = PT_WTRV;
}
