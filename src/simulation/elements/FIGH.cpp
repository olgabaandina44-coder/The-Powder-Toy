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

	struct LongTermGenome
	{
		bool hasBest = false;
		float bestAge = 0.0f;
		float bestExp = 0.0f;
		float w1[8][12]{};
		float w2[3][8]{};
	};

	static LongTermGenome longTermPool;

	struct NeuralBrain
	{
		bool initialized = false;
		float w1[8][12]{};
		float w2[3][8]{};
		float lastIn[12]{};
		float lastHid[8]{};
		float lastOut[3]{};

		// Long-term & short-term memory
		float experience = 0.0f;
		float age = 0.0f;
		bool hasDangerMem = false;
		float dangerX = 0.0f;
		float dangerY = 0.0f;
		float dangerStrength = 0.0f;
		bool hasSafeMem = false;
		float safeX = 0.0f;
		float safeY = 0.0f;

		// Human physiology & hidden 5-pixel powder inventory
		int o2Reserve = 180;
		float stamina = 100.0f;
		InvSlot inv[5]{};

		void reset(Simulation *sim, float startX, float startY)
		{
			initialized = true;
			age = 0.0f;
			hasDangerMem = false;
			dangerStrength = 0.0f;
			hasSafeMem = true;
			safeX = startX;
			safeY = startY;
			o2Reserve = 180;
			stamina = 100.0f;
			for (int s = 0; s < 5; s++)
				inv[s] = InvSlot{};

			if (longTermPool.hasBest)
			{
				// Inherit long-term population experience with small adaptive mutation
				experience = std::min(40.0f, longTermPool.bestExp * 0.35f);
				for (int h = 0; h < 8; h++)
				{
					for (int inp = 0; inp < 12; inp++)
					{
						float mut = float(sim->rng.between(-12, 12)) * 0.01f;
						w1[h][inp] = restrict_flt(longTermPool.w1[h][inp] + mut, -2.5f, 2.5f);
					}
					for (int o = 0; o < 3; o++)
					{
						float mut = float(sim->rng.between(-12, 12)) * 0.01f;
						w2[o][h] = restrict_flt(longTermPool.w2[o][h] + mut, -2.5f, 2.5f);
					}
				}
			}
			else
			{
				experience = 0.0f;
				for (int h = 0; h < 8; h++)
				{
					for (int inp = 0; inp < 12; inp++)
						w1[h][inp] = float(sim->rng.between(-35, 35)) * 0.01f;
					for (int o = 0; o < 3; o++)
						w2[o][h] = float(sim->rng.between(-35, 35)) * 0.01f;
				}
				// Innate survival reflexes
				w1[0][0] = 0.9f;  w1[0][1] = -0.9f; // Avoid immediate hazard
				w1[1][2] = 0.8f;  w1[1][3] = -0.8f; // Seek oxygen gradient
				w1[2][4] = 0.9f;                    // Jump over obstacles
				w1[3][8] = 0.85f; w1[3][9] = 0.6f;  // Short-term memory avoidance
				w2[0][0] = 1.1f;  w2[0][1] = 0.95f; w2[0][3] = 1.0f;
				w2[1][2] = 1.2f;
			}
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
	Description = "Realistic Bio-Agent with short/long-term neural memory, human physiology (36.6C, O2->CO2), and 5-pixel hidden powder inventory.";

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
		brain.reset(sim, float(x), float(y));

	brain.age += 1.0f;

	// 1. Scan local environment (radius 7)
	const float normalBodyTemp = 309.75f; // 36.6 C
	float envTempSum = 0.0f;
	int envCount = 0;
	int o2Count = 0;
	int gasTotal = 0;
	int o2Id = -1;
	float hazardLeft = 0.0f, hazardRight = 0.0f;
	float o2Left = 0.0f, o2Right = 0.0f;
	bool otherHazardNearby = false;
	bool heatHazardNearby = false;
	bool coldHazardNearby = false;
	bool peerPanic = false;

	for (int dy = -7; dy <= 7; dy++)
	{
		for (int dx = -7; dx <= 7; dx++)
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
			{
				int otherFid = parts[ID(r)].tmp;
				if (otherFid >= 0 && otherFid < MAX_FIGHTERS && otherFid != fid)
				{
					int pe = sim->fighters[otherFid].elem;
					if (pe == PT_FIRE || pe == PT_YELW || pe == PT_LAVA || pe == PT_ICEI)
						peerPanic = true;
				}
				continue;
			}

			float ptTemp = parts[ID(r)].temp;
			envTempSum += ptTemp;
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

			bool isHot = (ptTemp > 335.0f || rt == PT_LAVA || rt == PT_PLSM || rt == PT_FIRE);
			bool isCold = (ptTemp < 265.0f || rt == PT_ICEI || rt == PT_SNOW || rt == PT_CRYO);
			bool isToxicOrRad = (rt == PT_ACID || rt == PT_NEUT || rt == PT_PROT || rt == PT_BENZ ||
			                     rt == PT_CHLF || (elements[rt].Properties & (PROP_DEADLY | PROP_RADIOACTIVE)));

			if (isHot || isCold || isToxicOrRad)
			{
				float w = 1.0f / (1.0f + std::abs(dx) + std::abs(dy));
				if (dx < 0) hazardLeft += w;
				else if (dx > 0) hazardRight += w;

				if (std::abs(dx) <= 3 && std::abs(dy) <= 3)
				{
					if (isHot) heatHazardNearby = true;
					if (isCold) coldHazardNearby = true;
					if (isToxicOrRad) otherHazardNearby = true;
				}
			}
		}
	}

	// 2. Realistic human thermoregulation around 36.6 C
	float localPv = sim->pv[y / CELL][x / CELL];
	float ambientTemp = (envCount > 0) ? (envTempSum / envCount) : (295.15f + localPv * 0.5f);
	parts[i].temp += (ambientTemp - parts[i].temp) * 0.012f;
	parts[i].temp += (normalBodyTemp - parts[i].temp) * 0.045f;

	bool tooHot = (parts[i].temp > 311.65f || heatHazardNearby);   // > 38.5 C
	bool tooCold = (parts[i].temp < 308.15f || coldHazardNearby);  // < 35.0 C

	// 3. Realistic breathing (O2 -> CO2), hypoxia & hyperoxia
	float o2Ratio = 0.21f;
	if (figh->isSwimming || localPv < -5.0f)
		o2Ratio = 0.0f;
	else if (gasTotal >= 4)
		o2Ratio = float(o2Count) / float(gasTotal);

	int metabolicCost = (figh->comm != 0) ? 2 : 1;
	if (o2Ratio >= 0.14f && o2Ratio <= 0.62f)
	{
		brain.o2Reserve = std::min(240, brain.o2Reserve + 2);
		int breathPeriod = (figh->comm != 0) ? 30 : 55;
		if (o2Id >= 0 && sim->rng.chance(1, breathPeriod))
		{
			sim->part_change_type(o2Id, int(parts[o2Id].x + 0.5f), int(parts[o2Id].y + 0.5f), PT_CO2);
		}
	}
	else
	{
		brain.o2Reserve = std::max(0, brain.o2Reserve - metabolicCost);
	}

	bool hypoxia = (brain.o2Reserve <= 25);
	bool hyperoxia = (o2Ratio > 0.62f && o2Count >= 6);
	bool barotrauma = (std::abs(localPv) > 18.0f);
	bool otherDanger = otherHazardNearby || barotrauma || peerPanic;

	bool anyStress = hypoxia || hyperoxia || tooHot || tooCold || otherDanger;

	if (sim->rng.chance(1, 12))
	{
		if (anyStress)
			parts[i].life = std::max(0, parts[i].life - 1);
		else if (parts[i].life < 100 && brain.o2Reserve > 110)
			parts[i].life = std::min(100, parts[i].life + 1);
	}

	// 4. Short-term spatial memory (Hippocampus)
	if (anyStress)
	{
		brain.hasDangerMem = true;
		brain.dangerX = float(x);
		brain.dangerY = float(y);
		brain.dangerStrength = 1.0f;
	}
	else
	{
		if (brain.dangerStrength > 0.0f)
		{
			brain.dangerStrength = std::max(0.0f, brain.dangerStrength - 0.0025f);
			if (brain.dangerStrength <= 0.01f)
				brain.hasDangerMem = false;
		}
		if (sim->rng.chance(1, 40))
		{
			brain.hasSafeMem = true;
			brain.safeX = float(x);
			brain.safeY = float(y);
		}
	}

	// 5. Hidden 5-pixel powder inventory (local pickup & local spawn within 2px)
	int emptySlot = -1;
	for (int s = 0; s < 5; s++)
	{
		if (brain.inv[s].type == 0)
		{
			emptySlot = s;
			break;
		}
	}

	if (emptySlot >= 0 && !anyStress && sim->rng.chance(1, 10))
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
					if (brain.experience > 8.0f || sim->rng.chance(1, 3))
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

	// Spawn stored powder locally (radius 2) to block hazards or drafts
	if (otherHazardNearby || barotrauma || figh->frustration > 15)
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

	// 6. Long-term reinforcement learning & population genome update
	float reward = 0.0f;
	if (parts[i].life < figh->prevLife || anyStress)
		reward = -0.8f;
	else
		reward = 0.16f;

	float lr = 0.028f * reward;
	for (int h = 0; h < 8; h++)
	{
		for (int inp = 0; inp < 12; inp++)
			brain.w1[h][inp] = restrict_flt(brain.w1[h][inp] + lr * brain.lastHid[h] * brain.lastIn[inp], -2.5f, 2.5f);
		for (int o = 0; o < 3; o++)
			brain.w2[o][h] = restrict_flt(brain.w2[o][h] + lr * brain.lastOut[o] * brain.lastHid[h], -2.5f, 2.5f);
	}

	if (reward > 0.0f)
		brain.experience = std::min(100.0f, brain.experience + 0.055f);
	else
		brain.experience = std::min(100.0f, brain.experience + 0.22f);

	// Save best survivor into long-term population memory
	if (brain.experience > 75.0f && brain.age > longTermPool.bestAge)
	{
		longTermPool.hasBest = true;
		longTermPool.bestAge = brain.age;
		longTermPool.bestExp = brain.experience;
		for (int h = 0; h < 8; h++)
		{
			for (int inp = 0; inp < 12; inp++)
				longTermPool.w1[h][inp] = brain.w1[h][inp];
			for (int o = 0; o < 3; o++)
				longTermPool.w2[o][h] = brain.w2[o][h];
		}
	}

	// 7. Exact 8-color head indicator system
	if (hypoxia)
		figh->elem = PT_YELW; // Yellow: oxygen deprivation (hypoxia)
	else if (hyperoxia)
		figh->elem = PT_PLNT; // Green: oxygen oversaturation (hyperoxia)
	else if (tooHot)
		figh->elem = PT_LAVA; // Orange: too hot (hyperthermia)
	else if (tooCold)
		figh->elem = PT_ICEI; // Light blue: too cold (hypothermia)
	else if (otherDanger)
		figh->elem = PT_FIRE; // Red: all other dangers
	else if (brain.experience < 35.0f)
		figh->elem = PT_PINK; // Pink: initial learning level + favorable conditions
	else if (brain.experience < 80.0f)
		figh->elem = PT_PRPL; // Purple: medium learning level + favorable conditions
	else
		figh->elem = PT_SNOW; // White: maximum learning level + favorable conditions

	// 8. Forward pass of neural network (12 inputs -> 8 hidden -> 3 outputs)
	bool wallLeft = (x > 2 && pmap[y][x - 2] != 0);
	bool wallRight = (x < XRES - 3 && pmap[y][x + 2] != 0);

	float memDangerDir = 0.0f;
	if (brain.hasDangerMem)
	{
		float dxMem = float(x) - brain.dangerX;
		if (std::abs(dxMem) < 45.0f)
			memDangerDir = restrict_flt((dxMem >= 0.0f ? 1.0f : -1.0f) * brain.dangerStrength, -1.5f, 1.5f);
	}

	float memSafeDir = 0.0f;
	if (brain.hasSafeMem && anyStress)
	{
		float dxSafe = brain.safeX - float(x);
		memSafeDir = restrict_flt(dxSafe * 0.05f, -1.2f, 1.2f);
	}

	brain.lastIn[0] = restrict_flt(hazardLeft, 0.0f, 2.0f);
	brain.lastIn[1] = restrict_flt(hazardRight, 0.0f, 2.0f);
	brain.lastIn[2] = restrict_flt(o2Left * 0.2f, 0.0f, 2.0f);
	brain.lastIn[3] = restrict_flt(o2Right * 0.2f, 0.0f, 2.0f);
	brain.lastIn[4] = (wallLeft || wallRight || figh->isSwimming) ? 1.0f : 0.0f;
	brain.lastIn[5] = (hypoxia || hyperoxia) ? 1.0f : 0.0f;
	brain.lastIn[6] = restrict_flt((parts[i].temp - normalBodyTemp) * 0.12f, -1.5f, 1.5f);
	brain.lastIn[7] = restrict_flt(localPv * 0.05f, -1.5f, 1.5f);
	brain.lastIn[8] = memDangerDir;
	brain.lastIn[9] = memSafeDir;
	brain.lastIn[10] = peerPanic ? 1.0f : 0.0f;
	brain.lastIn[11] = 1.0f; // Bias

	for (int h = 0; h < 8; h++)
	{
		float sum = 0.0f;
		for (int inp = 0; inp < 12; inp++)
			sum += brain.w1[h][inp] * brain.lastIn[inp];
		brain.lastHid[h] = std::tanh(sum);
	}

	for (int o = 0; o < 3; o++)
	{
		float sum = 0.0f;
		for (int h = 0; h < 8; h++)
			sum += brain.w2[o][h] * brain.lastHid[h];
		brain.lastOut[o] = std::tanh(sum);
	}

	// Motor control: no shooting, no aimless chasing, natural stamina pacing
	figh->comm = 0;
	float moveSignal = brain.lastOut[0] + memDangerDir * 0.45f + memSafeDir * 0.35f;

	if (anyStress || std::abs(moveSignal) > 0.38f)
	{
		if (moveSignal > 0.15f)
			figh->comm = 2; // Right
		else if (moveSignal < -0.15f)
			figh->comm = 1; // Left
		else if (anyStress)
			figh->comm = sim->rng.between(1, 2);
		brain.stamina = std::max(0.0f, brain.stamina - 0.15f);
	}
	else
	{
		brain.stamina = std::min(100.0f, brain.stamina + 0.25f);
		if (brain.stamina > 40.0f && sim->rng.chance(1, 40))
			figh->comm = sim->rng.between(0, 2);
	}

	if ((brain.lastOut[1] > 0.45f && (wallLeft || wallRight || anyStress)) || figh->isSwimming)
	{
		figh->comm |= 4; // Jump / swim up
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
			Element_FIGH_NewFighter(sim, sim->parts[i].tmp, i, PT_PINK);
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
		sim->fighters[i].elem = PT_PINK;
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
	sim->fighters[fighterID].elem = PT_PINK;
	sim->fighters[fighterID].spwn = true;

	sim->fighters[fighterID].frustration = 0;
	sim->fighters[fighterID].prevLife = 100;
	sim->fighters[fighterID].prevScore = 0;
	if (fighterID >= 0 && fighterID < MAX_FIGHTERS)
	{
		float sx = (i >= 0) ? sim->parts[i].x : float(XRES / 2);
		float sy = (i >= 0) ? sim->parts[i].y : float(YRES / 2);
		brains[fighterID].reset(sim, sx, sy);
	}
}
