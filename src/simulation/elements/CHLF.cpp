#include "simulation/ElementCommon.h"

static int update(UPDATE_FUNC_ARGS);

void Element::Element_CHLF()
{
	Identifier = "DEFAULT_PT_CHLF";
	Name = "CHLF";
	Colour = 0xC8DCE8_rgb;
	MenuVisible = 1;
	MenuSection = SC_LIQUID;
	Enabled = 1;

	Advection = 0.55f;
	AirDrag = 0.01f * CFDS;
	AirLoss = 0.98f;
	Loss = 0.95f;
	Collision = 0.0f;
	Gravity = 0.15f;
	Diffusion = 0.00f;
	HotAir = 0.000f * CFDS;
	Falldown = 2;

	Flammable = 0;
	Explosive = 0;
	Meltable = 0;
	Hardness = 20;

	Weight = 42;

	HeatConduct = 26;
	Description = "Chloroform (CHCl3). Dense solvent (1.49 g/cm3, sinks beneath water); boils at +61.2C, toxic to organisms, decomposes into phosgene/HCl when heated with O2.";

	Properties = TYPE_LIQUID;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = IPH;
	HighPressureTransition = NT;
	LowTemperature = 209.65f;
	LowTemperatureTransition = PT_ICEI;
	HighTemperature = 334.35f;
	HighTemperatureTransition = PT_GAS;

	Update = &update;
}

static int update(UPDATE_FUNC_ARGS)
{
	for (int ry = -1; ry <= 1; ry++)
	{
		for (int rx = -1; rx <= 1; rx++)
		{
			if (!rx && !ry)
				continue;
			int r = pmap[y + ry][x + rx];
			if (!r)
				continue;
			int rt = TYP(r);
			if (rt == PT_O2 && parts[i].temp > 420.0f && sim->rng.chance(1, 12))
			{
				sim->part_change_type(ID(r), x + rx, y + ry, PT_SMKE);
				sim->part_change_type(i, x, y, PT_ACID);
				return 1;
			}
			if ((rt == PT_STKM || rt == PT_STKM2 || rt == PT_FIGH) && sim->rng.chance(1, 10))
			{
				parts[ID(r)].life = std::max(0, parts[ID(r)].life - 4);
			}
		}
	}
	return 0;
}
