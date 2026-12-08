#include "simulation/ElementCommon.h"

static int update(UPDATE_FUNC_ARGS);

void Element::Element_GNOT()
{
	Identifier = "DEFAULT_PT_GNOT";
	Name = "GNOT";
	Colour = 0xE74C3C_rgb;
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
	HeatConduct = 0;
	Description = "Logic NOT inverter. Continuously energizes NSCN unless a PSCN/INWR input is active.";

	Properties = TYPE_SOLID;
	Update = &update;
}

static int update(UPDATE_FUNC_ARGS)
{
	bool hasInput = false;
	for (int ry = -1; ry <= 1; ry++)
	{
		for (int rx = -1; rx <= 1; rx++)
		{
			if (!rx && !ry) continue;
			int r = pmap[y + ry][x + rx];
			if (TYP(r) == PT_SPRK && (parts[ID(r)].ctype == PT_PSCN || parts[ID(r)].ctype == PT_INWR))
				hasInput = true;
		}
	}
	if (!hasInput)
	{
		for (int ry = -1; ry <= 1; ry++)
		{
			for (int rx = -1; rx <= 1; rx++)
			{
				if (!rx && !ry) continue;
				int r = pmap[y + ry][x + rx];
				if (TYP(r) == PT_NSCN)
				{
					sim->part_change_type(ID(r), x + rx, y + ry, PT_SPRK);
					parts[ID(r)].life = 4;
					parts[ID(r)].ctype = PT_NSCN;
				}
			}
		}
	}
	return 0;
}
