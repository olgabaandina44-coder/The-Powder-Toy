#include "simulation/ElementCommon.h"

static int update(UPDATE_FUNC_ARGS);

void Element::Element_GAND()
{
	Identifier = "DEFAULT_PT_GAND";
	Name = "GAND";
	Colour = 0x2B7A78_rgb;
	MenuVisible = 1;
	MenuSection = SC_ELEC;
	Enabled = 1;

	Advection = 0.0f;
	AirDrag = 0.00f * CFDS;
	AirLoss = 0.90f;
	Loss = 0.00f;
	Collision = 0.0f;
	Gravity = 0.0f;
	Diffusion = 0.00f;
	HotAir = 0.000f * CFDS;
	Falldown = 0;

	Flammable = 0;
	Explosive = 0;
	Meltable = 0;
	Hardness = 1;

	Weight = 100;

	HeatConduct = 10;
	Description = "AND Logic Gate. Outputs a spark pulse to NSCN/METL only when 2 or more adjacent inputs are energized.";

	Properties = TYPE_SOLID | PROP_NOCTYPEDRAW;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = IPH;
	HighPressureTransition = NT;
	LowTemperature = ITL;
	LowTemperatureTransition = NT;
	HighTemperature = 1600.0f;
	HighTemperatureTransition = PT_LAVA;

	Update = &update;
}

static int update(UPDATE_FUNC_ARGS)
{
	if (parts[i].tmp > 0)
	{
		parts[i].tmp--;
		return 0;
	}
	int activeInputs = 0;
	for (int ry = -1; ry <= 1; ry++)
	{
		for (int rx = -1; rx <= 1; rx++)
		{
			if (!rx && !ry)
				continue;
			int r = pmap[y + ry][x + rx];
			if (!r)
				continue;
			if (TYP(r) == PT_SPRK && parts[ID(r)].life >= 2)
				activeInputs++;
		}
	}
	if (activeInputs >= 2)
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
				if (rt == PT_NSCN || rt == PT_METL || rt == PT_INST)
				{
					sim->spark_conductive(ID(r), x + rx, y + ry);
				}
			}
		}
		parts[i].tmp = 6;
	}
	return 0;
