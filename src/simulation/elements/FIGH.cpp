#include "simulation/ElementCommon.h"
#include "STKM.h"
#include <cmath>
#include <algorithm>

static int update(UPDATE_FUNC_ARGS);
static bool createAllowed(ELEMENT_CREATE_ALLOWED_FUNC_ARGS);
static void changeType(ELEMENT_CHANGETYPE_FUNC_ARGS);
static void Free(Simulation *sim, unsigned char i);

namespace
{
	struct InvSlot
	{
		int type = 0;
		float temp = 295.15f;
	};

	struct NeuralBrain
	{
		bool initialized = false;
		float w1[6][8]{};
		float w2[3][6]{};
		float lastIn[8]{};
		float lastHid[6]{};
		float lastOut[3]{};
		float experience = 0.0f;
		int o2Reserve = 180;
		InvSlot inv[5]{};

		void reset(Simulation *sim)
		{
			initialized = true;
			experience = 0.0f;
			o2Reserve = 180;
			for (int s = 0; s < 5; s++)
				inv[s] = InvSlot{};
			for (int h = 0; h < 6; h++)
			{
				for (int inp = 0; inp < 8; inp++)
					w1[h][inp] = float(sim->rng.between(-40, 40)) * 0.01f;
				for (int o = 0; o < 3; o++)
					w2[o][h] = float(sim->rng.between(-40, 40)) * 0.01f;
			}
			// Innate survival reflexes refined by learning
			w1[0][0] = 0.8f;  w1[0][1] = -0.8f; // Avoid left/right hazard
			w1[1][2] = 0.7f;  w1[1][3] = -0.7f; // Seek O2 gradient
			w1[2][4] = 0.9f;                    // Jump when blocked or hurt
			w2[0][0] = 1.1f;  w2[0][1] = 0.9f;  // Move direction
			w2[1][2] = 1.2f;                    // Jump output
		}
	};

	static NeuralBrain brains[MAX_FIGHTERS];
}

void Element::Element_FIGH()
{
	Identifier = "DEFAULT_PT_FIGH";
	Name = "FIGH";
	Colour = 0xFFE0A0_rgb;
	MenuVisible = 1;
	MenuSection = SC_SPECIAL;
	Enabled = 1;

	Advection = 0.5f;
	AirDrag = 0.00f * CFDS;
	AirLoss = 0.2f;
	Loss = 1.0f;
	Collision = 0.0f;
	Gravity = 0.0f;
	NewtonianGravity = 0.0f;
	Diffusion = 0.0f;
	HotAir = 0.00f * CFDS;
	Falldown = 0;

	Flammable = 0;
	Explosive = 0;
	Meltable = 0;
	Hardness = 0;

	Weight = 50;

	DefaultProperties.temp = 309.75f; // 36.6 C human body temperature
	HeatConduct = 0;
	Description = "Autonomous Bio-Agent with self-learning neural network, human physiology (36.6C, O2->CO2), and hidden 5-pixel powder inventory.";

	Properties = TYPE_ENERGY | PROP_NOCTYPEDRAW;
	CarriesTypeIn = 1U << FIELD_CTYPE;

	LowPressure = IPL;
	LowPressureTransition = NT;
	HighPressure = IPH;
	HighPressureTransition = NT;
	LowTemperature = ITL;
	LowTemperatureTransition = NT;
	HighTemperature = 620.0f;
	HighTemperatureTransition = PT_FIRE;

	DefaultProperties.life = 100;

	Update = &update;
	Graphics = &Element_STKM_graphics;
	CreateAllowed = &createAllowed;
	ChangeType = &changeType;
}

static int update(UPDATE_FUNC_ARGS)
{
	auto &sd = SimulationData::CRef();
	auto &elements = sd.elements;
	if (parts[i].tmp < 0 || parts[i].tmp >= MAX_FIGHTERS)
	{
		sim->kill_part(i);
		return 1;
	}
	unsigned char fid = (unsigned char)parts[i].tmp;
	fighterst *figh = &sim->fighters[fid];
	NeuralBrain &brain = brains[fid];
	if (!brain.initialized)
		brain.reset(sim);

	// 1. Human physiology: 36.6 C homeostasis, breathing O2 -> CO2, hypoxia & hyperoxia
	const float normalBodyTemp = 309.75f; // 36.6 C
	float envTempSum = 0.0f;
	int envCount = 0;
	int o2Count = 0;
	int gasTotal = 0;
	int o2Id = -1;
	float hazardLeft = 0.0f, hazardRight = 0.0f;
	float o2Left = 0.0f, o2Right = 0.0f;
	bool dangerNearby = false;

	for (int dy = -6; dy <= 6; dy++)
	{
		for (int dx = -6; dx <= 6; dx++)
		{
			int nx = x + dx;
			int ny = y + dy;
			if (nx < 1 || nx >= XRES - 1 || ny < 1 || ny >= YRES - 1)
				continue;
			int r = pmap[ny][nx];
			if (!r)
				continue;
			int rt = TYP(r);
			if (rt == PT_FIGH)
				continue;

			envTempSum += parts[ID(r)].temp;
			envCount++;

			if (elements[rt].Properties & TYPE_GAS)
				gasTotal++;

			if (rt == PT_O2)
			{
				o2Count++;
				if (dx < 0) o2Left += 1.0f;
				else if (dx > 0) o2Right += 1.0f;
				if (std::abs(dx) <= 2 && std::abs(dy) <= 2)
					o2Id = ID(r);
			}
			else if (rt == PT_PLNT)
			{
				if (dx < 0) o2Left += 0.5f;
				else if (dx > 0) o2Right += 0.5f;
			}

			bool isHazard = (rt == PT_ACID || rt == PT_LAVA || rt == PT_PLSM || rt == PT_FIRE ||
			                 rt == PT_NEUT || rt == PT_BENZ || rt == PT_CHLF ||
			                 (elements[rt].Properties & (PROP_DEADLY | PROP_RADIOACTIVE)) ||
			                 parts[ID(r)].temp > 340.0f || parts[ID(r)].temp < 255.0f);
			if (isHazard)
			{
				float weight = 1.0f / (1.0f + std::abs(dx) + std::abs(dy));
				if (dx < 0) hazardLeft += weight;
				else if (dx > 0) hazardRight += weight;
				if (std::abs(dx) <= 3 && std::abs(dy) <= 3)
					dangerNearby = true;
			}
		}
	}

	float ambientTemp = (envCount > 0) ? (envTempSum / envCount) : sim->pv[y / CELL][x / CELL] + 295.15f;
	// Body thermoregulation around 36.6 C
	parts[i].temp += (ambientTemp - parts[i].temp) * 0.015f;
	parts[i].temp += (normalBodyTemp - parts[i].temp) * 0.04f;

	// Breathing & oxygen saturation (normal ~21%, hypoxia <16%, hyperoxia >60%)
	float o2Ratio = (gasTotal > 0) ? (float(o2Count) / float(gasTotal)) : (o2Count > 0 ? 0.21f : 0.0f);
	if (figh->isSwimming)
		o2Ratio = 0.0f;

	if (o2Ratio >= 0.14f && o2Ratio <= 0.62f)
	{
		brain.o2Reserve = std::min(240, brain.o2Reserve + 2);
		if (o2Id >= 0 && sim->rng.chance(1, 45))
		{
			// Inhale O2 -> exhale CO2
			sim->part_change_type(o2Id, int(parts[o2Id].x + 0.5f), int(parts[o2Id].y + 0.5f), PT_CO2);
		}
	}
	else
	{
		brain.o2Reserve = std::max(0, brain.o2Reserve - 1);
	}

	// Physiological damage / recovery
	bool hypoxia = (brain.o2Reserve <= 20);
	bool hyperoxia = (o2Ratio > 0.65f && o2Count >= 6);
	bool thermalStress = (parts[i].temp > 315.15f || parts[i].temp < 301.15f); // >42C or <28C

	if (sim->rng.chance(1, 12))
	{
		if (hypoxia || hyperoxia || thermalStress || dangerNearby)
		{
			parts[i].life = std::max(0, parts[i].life - 1);
		}
		else if (parts[i].life < 100 && brain.o2Reserve > 100)
		{
			parts[i].life = std::min(100, parts[i].life + 1);
		}
	}

	// 2. Hidden 5-pixel powder inventory (local pickup & local spawn within 2px)
	int emptySlot = -1;
	for (int s = 0; s < 5; s++)
	{
		if (brain.inv[s].type == 0)
		{
			emptySlot = s;
			break;
		}
	}

	// Pick up useful non-radioactive powder right next to body (radius 2)
	if (emptySlot >= 0 && sim->rng.chance(1, 8))
	{
		for (int dy = -2; dy <= 2 && emptySlot >= 0; dy++)
		{
			for (int dx = -2; dx <= 2; dx++)
			{
				int nx = x + dx, ny = y + dy;
				if (nx < 1 || nx >= XRES - 1 || ny < 1 || ny >= YRES - 1)
					continue;
				int r = pmap[ny][nx];
				if (!r)
					continue;
				int rt = TYP(r);
				if ((elements[rt].Properties & TYPE_PART) &&
				    !(elements[rt].Properties & (PROP_RADIOACTIVE | PROP_DEADLY)) &&
				    rt != PT_URAN && rt != PT_PLUT)
				{
					// Neural decision to pick up powder
					if (brain.experience > 10.0f || sim->rng.chance(1, 3))
					{
						brain.inv[emptySlot].type = rt;
						brain.inv[emptySlot].temp = parts[ID(r)].temp;
						sim->kill_part(ID(r));
						emptySlot = -1;
						break;
					}
				}
			}
		}
	}

	// Spawn stored powder locally (radius 2) when needed for survival
	if (dangerNearby || thermalStress || (figh->frustration > 15))
	{
		for (int s = 0; s < 5; s++)
		{
			if (brain.inv[s].type != 0)
			{
				int spawnX = x + ((hazardRight > hazardLeft) ? 2 : -2);
				int spawnY = y + 1;
				if (spawnX > 1 && spawnX < XRES - 1 && spawnY > 1 && spawnY < YRES - 1 && !pmap[spawnY][spawnX])
				{
					int np = sim->create_part(-1, spawnX, spawnY, brain.inv[s].type);
					if (np >= 0)
						parts[np].temp = brain.inv[s].temp;
					brain.inv[s] = InvSlot{};
					break;
				}
			}
		}
	}

	// 3. Reinforcement Learning update (Reward = survival & homeostasis)
	float reward = 0.0f;
	if (parts[i].life < figh->prevLife)
		reward = -1.0f;
	else if (!hypoxia && !hyperoxia && !thermalStress && !dangerNearby)
		reward = 0.15f;

	if (reward != 0.0f)
	{
		float lr = 0.03f * reward;
		for (int h = 0; h < 6; h++)
		{
			for (int inp = 0; inp < 8; inp++)
				brain.w1[h][inp] = restrict_flt(brain.w1[h][inp] + lr * brain.lastHid[h] * brain.lastIn[inp], -2.5f, 2.5f);
			for (int o = 0; o < 3; o++)
				brain.w2[o][h] = restrict_flt(brain.w2[o][h] + lr * brain.lastOut[o] * brain.lastHid[h], -2.5f, 2.5f);
		}
		if (reward > 0.0f)
			brain.experience = std::min(100.0f, brain.experience + 0.05f);
		else
			brain.experience = std::min(100.0f, brain.experience + 0.25f); // Learns fast from pain
	}

	// Head color indicator via figh->elem (no shooting)
	if (hypoxia || hyperoxia || thermalStress || dangerNearby)
		figh->elem = PT_FIRE; // Red alert
	else if (brain.experience < 35.0f)
		figh->elem = PT_WATR; // Blue novice
	else if (brain.experience < 80.0f)
		figh->elem = PT_PLNT; // Emerald adapting
	else
		figh->elem = PT_GOLD; // Gold survival master

	// 4. Forward pass of neural network (8 inputs -> 6 hidden -> 3 motor outputs)
	bool wallLeft = (x > 2 && pmap[y][x - 2] != 0);
	bool wallRight = (x < XRES - 3 && pmap[y][x + 2] != 0);

	brain.lastIn[0] = restrict_flt(hazardLeft, 0.0f, 2.0f);
	brain.lastIn[1] = restrict_flt(hazardRight, 0.0f, 2.0f);
	brain.lastIn[2] = restrict_flt(o2Left * 0.2f, 0.0f, 2.0f);
	brain.lastIn[3] = restrict_flt(o2Right * 0.2f, 0.0f, 2.0f);
	brain.lastIn[4] = (wallLeft || wallRight || figh->isSwimming) ? 1.0f : 0.0f;
	brain.lastIn[5] = (hypoxia || hyperoxia) ? 1.0f : 0.0f;
	brain.lastIn[6] = restrict_flt((parts[i].temp - normalBodyTemp) * 0.1f, -1.5f, 1.5f);
	brain.lastIn[7] = 1.0f; // Bias

	for (int h = 0; h < 6; h++)
	{
		float sum = 0.0f;
		for (int inp = 0; inp < 8; inp++)
			sum += brain.w1[h][inp] * brain.lastIn[inp];
		brain.lastHid[h] = std::tanh(sum);
	}

	for (int o = 0; o < 3; o++)
	{
		float sum = 0.0f;
		for (int h = 0; h < 6; h++)
			sum += brain.w2[o][h] * brain.lastHid[h];
		brain.lastOut[o] = std::tanh(sum);
	}

	// Motor control: no shooting, no aimless chasing
	figh->comm = 0;
	bool urgentNeed = hypoxia || hyperoxia || thermalStress || dangerNearby;
	float moveSignal = brain.lastOut[0];

	if (urgentNeed || std::abs(moveSignal) > 0.35f)
	{
		if (moveSignal > 0.15f)
			figh->comm = 2; // Right
		else if (moveSignal < -0.15f)
			figh->comm = 1; // Left
		else if (urgentNeed)
			figh->comm = sim->rng.between(1, 2);
	}
	else if (sim->rng.chance(1, 35))
	{
		// Calm occasional stroll when homeostasis is comfortable
		figh->comm = sim->rng.between(0, 2);
	}

	if ((brain.lastOut[1] > 0.45f && (wallLeft || wallRight || urgentNeed)) || figh->isSwimming)
	{
		figh->comm |= 4; // Jump / swim up for air
		figh->frustration++;
	}
	else
	{
		figh->frustration = 0;
	}

	figh->prevLife = parts[i].life;
	figh->pcomm = figh->comm;

	Element_STKM_run_stickman(figh, UPDATE_FUNC_SUBCALL_ARGS);
	return 0;
}

static bool createAllowed(ELEMENT_CREATE_ALLOWED_FUNC_ARGS)
{
	return Element_FIGH_CanAlloc(sim);
}

static void changeType(ELEMENT_CHANGETYPE_FUNC_ARGS)
{
	if (to == PT_FIGH)
	{
		sim->parts[i].tmp = Element_FIGH_Alloc(sim);
		if (sim->parts[i].tmp >= 0)
			Element_FIGH_NewFighter(sim, sim->parts[i].tmp, i, PT_WATR);
	}
	else
	{
		Free(sim, (unsigned char)sim->parts[i].tmp);
	}
}

bool Element_FIGH_CanAlloc(Simulation *sim)
{
	return sim->fighcount < MAX_FIGHTERS;
}

int Element_FIGH_Alloc(Simulation *sim)
{
	if (sim->fighcount >= MAX_FIGHTERS)
		return -1;
	int i = 0;
	while (i < MAX_FIGHTERS && sim->fighters[i].spwn)
		i++;
	if (i < MAX_FIGHTERS)
	{
		sim->fighters[i].spwn = true;
		sim->fighters[i].elem = PT_WATR;
		sim->fighcount++;
		return i;
	}
	else return -1;
}

static void Free(Simulation *sim, unsigned char i)
{
	if (sim->fighters[i].spwn)
	{
		sim->fighters[i].spwn = false;
		sim->fighcount--;
	}
}

void Element_FIGH_NewFighter(Simulation *sim, int fighterID, int i, int elem)
{
	Element_STKM_init_legs(sim, &sim->fighters[fighterID], i);
	sim->fighters[fighterID].elem = PT_WATR;
	sim->fighters[fighterID].spwn = true;

	sim->fighters[fighterID].frustration = 0;
	sim->fighters[fighterID].prevLife = 100;
	sim->fighters[fighterID].prevScore = 0;
	if (fighterID >= 0 && fighterID < MAX_FIGHTERS)
		brains[fighterID].reset(sim);
}
