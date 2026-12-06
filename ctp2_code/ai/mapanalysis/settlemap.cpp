//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ source
// Description  : The SettleMap
// Id           : $Id$
//
//----------------------------------------------------------------------------
//
// Disclaimer
//
// THIS FILE IS NOT GENERATED OR SUPPORTED BY ACTIVISION.
//
// This material has been developed at apolyton.net by the Apolyton CtP2
// Source Code Project. Contact the authors at ctp2source@apolyton.net.
//
//----------------------------------------------------------------------------
//
// Compiler flags
//
// _DEBUG
// - Generate debug version when set.
//
// USE_WORLD_SIZE_CLASS
// - Decoupled WorldSize from MapPoint class.
//
//----------------------------------------------------------------------------
//
// Modifications from the original Activision code:
//
// - Modified GetSettleTargets so that no settle targets are found that cannot
//   be settled, because the player does not has any units for the tile in
//   question. (May 20th 2006 Martin Gühmann)
// - Corrected delete operator for array.
// - Improved settle radius determination on city growth.
// - Added player argument to AddTextToCell, so that we can select whose
//   stuff is shown. (30-Dec-2018 Martin Gühmann)
// - The AI starts to consider settle targets when a settler is almost
//   finished. (31-Dec-2018 Martin Gühmann)
// - Removed m_invalidCells, cells not suited for settling have a value of
//   zero. (03-Jan-2018 Martin Gühmann)
// - Invalid cells are owned by a city or adjacent to those. Do not use for
//   the settle map that is used for all civs the settle distance preferences
//   for one civ. The preferences are only used when selecting a settle
//   target or for checking whether there are targets. (03-Jan-2018 Martin Gühmann)
// - If a city has a population size of zero than all cells owned by this
//   city are treated as without a city owner. This frees the cells if a city
//   is being removed. When we are updating the cells, the city is officially
//   still on the map. (03-Jan-2018 Martin Gühmann)
// - The settle map is now also updated after city shrinking. (03-Jan-2018 Martin Gühmann)
//
//----------------------------------------------------------------------------

#include "c3.h"
#include "settlemap.h"

#include <functional>

#include "Cell.h"
#include "citydata.h"
#include "CityInfluenceIterator.h"
#include "CitySizeRecord.h"
#include "Diplomat.h"
#include "gfx_options.h"
#include "StrategyRecord.h"
#include "TerrainRecord.h"
#include "UnitRecord.h"
#include <algorithm>
#include <functional>
#include <utility>
#include <vector>
#include "World.h"                  // g_theWorld

namespace
{
	double const    VALUE_NEAR_EDGE_OF_WORLD    = -1.0;
}

SettleMap SettleMap::s_settleMap;

template<>
MapGrid<double>::MapGridArray MapGrid<double>::s_scratch = {};

SettleMap::SettleMap()
:
	m_settleValues()
{
}

//----------------------------------------------------------------------------
//
// Name       : SettleMap::ComputeSettleValue
//
// Description: Calculates a settling score for the given position, which is
//              independent of unit abilities to settle at a certain location.
//              The settle score is the sum of scores of tiles in a radius of
//              two tiles around the given position.
//
// Parameters : const MapPoint & pos: The position for that the settle
//                                    score should be computed.
//
// Globals    : g_theWorld: The game world
//
// Returns    : double:     The settle score for the given map position
//
// Remark(s)  : -
//
//----------------------------------------------------------------------------
double SettleMap::ComputeSettleValue(const MapPoint & pos, const Unit &city, PLAYER_INDEX player) const
{
	// Cannot be settled if this is already claimed by a city
	if(g_theWorld->GetCell(pos)->GetCityOwner().IsValid()
	&& g_theWorld->GetCell(pos)->GetCityOwner() != city)
		return 0.0;

	// Get a square containing 9 cells.
	// So that we can check all the neighbors.
	SquareIterator itNext(pos, 1);

	// Invalidate if a neighbor is owned by a city
	for(itNext.Start(); !itNext.End(); itNext.Next())
	{
		const Cell * cell = g_theWorld->GetCell(itNext.Pos());
		if(cell->GetCityOwner().IsValid() && cell->GetCityOwner() != city)
		{
			return 0.0;
		}
	}

	// The tiles a city founded here could work (radius 2, 21 tiles), each
	// valued by what it yields. A young city works only its best few tiles,
	// so those count 1.5 times, the rest 0.7 times: a site with a few rich
	// tiles beats one with many poor ones, while a uniform site keeps about
	// the old scale (21 tiles of about 50 to 80), which the strategies'
	// MinSettleScore and the settle goals' priorities are tuned to.
	std::vector<double> values;
	values.reserve(21);
	RadiusIterator it(pos, k_minimum_settle_city_size);

	for(it.Start(); !it.End(); it.Next())
	{
		const Cell * cell = g_theWorld->GetCell(it.Pos());
		if(!cell->GetCityOwner() || cell->GetCityOwner() == city)
		{
			bool const known = (player < 0) || !g_player[player] || g_player[player]->IsExplored(it.Pos());
			values.push_back(known ? TileValue(it.Pos()) : k_unknown_tile_value);
		}
	}

	std::sort(values.begin(), values.end(), std::greater<double>());

	double score = 0.0;
	for (size_t i = 0; i < values.size(); ++i)
	{
		score += values[i] * ((i < k_settle_best_tiles) ? 1.5 : 0.7);
	}

	return score;
}

//----------------------------------------------------------------------------
//
// Name       : SettleMap::TileValue
//
// Description: What a tile is worth to a city that works it: its food,
//              production and gold without tile improvements (rivers and
//              goods included), food counted most because it makes the city
//              grow. A good (trade resource) is worth a bonus on top, for
//              the trade routes it allows. Water tiles count three quarters:
//              before harbours they feed a city poorly, so a desert coast
//              (mostly ocean) is a poor site. Half was measured as well:
//              2.5% fewer advances by turn 150 in the AI benchmark.
//
//              The terrain's Score (terrain.txt) is no longer used: it valued
//              beach and ocean above every land tile and a good only as much
//              as the terrain under it (nothing on tundra, little on desert).
//
//----------------------------------------------------------------------------
double SettleMap::TileValue(const MapPoint & pos)
{
	const Cell * cell = g_theWorld->GetCell(pos);

	// Weights 6 / 3 / 1.5: a plains or grassland tile (15 food or 10 food
	// and 10 shields) comes to about the 80 its old Score gave.
	double value = 6.0 * cell->GetFoodFromTerrain()
	             + 3.0 * cell->GetShieldsFromTerrain()
	             + 1.5 * cell->GetGoldFromTerrain();

	sint32 good;
	if (g_theWorld->GetGood(cell, good))
	{
		value += 45.0;
	}

	if (g_theWorld->IsWater(pos))
	{
		value *= 0.75;
	}

	return value;
}

void SettleMap::Cleanup()
{
	m_settleValues.Cleanup();
}

void SettleMap::Initialize()
{
	sint32 const    x_size  = g_theWorld->GetWidth();
	sint32 const    y_size  = g_theWorld->GetHeight();
	MapPoint rc_pos;
	MapPoint xy_pos;

	m_settleValues.Clear();
	m_settleValues.Resize(x_size, y_size, 1);

	for(rc_pos.x = 0; rc_pos.x < x_size; rc_pos.x++)
	{
		for(rc_pos.y = 0; rc_pos.y < y_size; rc_pos.y++)
		{
#if defined(USE_WORLDSIZE_CLASS)
			xy_pos.rc2xy(rc_pos, g_theWorld->GetSize());
#else
			xy_pos.rc2xy(rc_pos, *g_theWorld->GetSize());
#endif
			double value    = VALUE_NEAR_EDGE_OF_WORLD;

			if ( ( g_theWorld->IsYwrap() ||
			       ( (xy_pos.y >= k_minimum_settle_city_size) &&
			         (xy_pos.y + k_minimum_settle_city_size <= y_size)
			       )
			     )
			     &&
			     (  g_theWorld->IsXwrap() ||
			        ( (xy_pos.x >= k_minimum_settle_city_size) &&
			          (xy_pos.x + k_minimum_settle_city_size <= (x_size * 2))
			        )
			     )
			   )
			{
				value = ComputeSettleValue(rc_pos, Unit());
			}

			m_settleValues.AddValue(rc_pos, value);
		}
	}
}

//void SettleMap::HandleCityStarvation(const Unit & city)

/// Update the settle target information when a city grows
/// \param city The city
void SettleMap::HandleCityGrowth(const Unit & city, sint32 oldSizeIndex)
{
	Assert(city.IsValid());
	MapPoint        cityPos   = city.RetPos();
	CityData *      citydata  = city.GetCityData();
	sint32          sizeIndex = citydata->GetSizeIndex() >= oldSizeIndex ? citydata->GetSizeIndex() : oldSizeIndex;
	sint32          radius    = g_theCitySizeDB->Get(sizeIndex)->GetIntRadius();

	// Make the radius one bigger to recalculate the 
	// values outside of the adjacent cells
	radius++;

	Unit ignoreCity = city.PopCount() > 0 ? Unit() : city;

	// Recalculate the settle values around the city
	SquareIterator settleIt(cityPos, radius);
	for(settleIt.Start(); !settleIt.End(); settleIt.Next())
	{
		MapPoint        claimPos    = settleIt.Pos();
		double const    new_value   = ComputeSettleValue(claimPos, ignoreCity);
		m_settleValues.SetGridValue(claimPos, new_value);
	}
}

double SettleMap::GetValue(const MapPoint & rc_pos, const PLAYER_INDEX & player) const
{
	double const value = m_settleValues.GetGridValue(rc_pos);
	Player const * player_ptr = (player >= 0) ? g_player[player] : NULL;
	if (!player_ptr || value <= 0.0)
	{
		return value;
	}

	if (!player_ptr->IsExplored(rc_pos) && !IsNextToExplored(rc_pos, player_ptr))
	{
		return 0.0;
	}

	// Fully explored: the stored value is what the player knows.
	RadiusIterator it(rc_pos, k_minimum_settle_city_size);
	for (it.Start(); !it.End(); it.Next())
	{
		if (!player_ptr->IsExplored(it.Pos()))
		{
			return ComputeSettleValue(rc_pos, Unit(), player);
		}
	}

	return value;
}

// A site at most k_settle_fog_margin tiles from what the player has
// explored: a human settles toward the fog as well, guessing the land there
// (k_unknown_tile_value). With one tile, a new civilisation found no site at
// all for its first turns (a city sees two or three tiles, sites must be
// MinSettleDistance from it), its settlers wandered as explorers and only
// one site at a time appeared.
bool SettleMap::IsNextToExplored(const MapPoint & pos, Player const * player_ptr)
{
	SquareIterator it(pos, k_settle_fog_margin);
	for (it.Start(); !it.End(); it.Next())
	{
		if (player_ptr->IsExplored(it.Pos()))
		{
			return true;
		}
	}

	return false;
}

double SettleMap::ComputeSiteValue(const MapPoint & pos, const PLAYER_INDEX & player) const
{
	if (player >= 0 && g_player[player] && !g_player[player]->IsExplored(pos)
	    && !IsNextToExplored(pos, g_player[player]))
	{
		return 0.0;
	}

	return ComputeSettleValue(pos, Unit(), player);
}

bool SettleMap::HasSettleTargets(const PLAYER_INDEX &playerId, bool isWater) const
{
	return CountSettleTargets(playerId, isWater, 1) > 0;
}

sint32 SettleMap::CountSettleTargets(const PLAYER_INDEX &playerId, bool isWater, sint32 maxCount) const
{
	sint32 count = 0;
	Player *player_ptr = g_player[playerId];
	Assert(player_ptr);
	if(!player_ptr)
		return 0;

	SettleTarget settle_target;

	sint32 settle_threshold         = 0;
	sint32 min_settle_distance      = 0;
	const StrategyRecord & strategy = Diplomat::GetDiplomat(playerId).GetCurrentStrategy();

	(void)strategy.GetMinSettleScore   (settle_threshold);
	(void)strategy.GetMinSettleDistance(min_settle_distance);

	MapPoint rc_pos;
	for(rc_pos.x = 0; rc_pos.x < g_theWorld->GetWidth(); rc_pos.x++)
	{
		for(rc_pos.y = 0; rc_pos.y < g_theWorld->GetHeight(); rc_pos.y++)
		{
			if(!CanSettlePos(rc_pos))
				continue;

			if(GetValue(rc_pos, playerId) <= settle_threshold)
			{
				continue;
			}

			if( g_theWorld->IsWater(rc_pos) == isWater
			&& !HasCityInSettleDistance(rc_pos, min_settle_distance)
			  )
			{
				if (++count >= maxCount)
				{
					return count;
				}
			}
		}
	}

	return count;
}

namespace
{
	// Whether a settle target is one of the kept sites.
	struct IsKeptTarget
	{
		explicit IsKeptTarget(std::vector<MapPoint> const & kept) : m_kept(kept) {}

		bool operator()(SettleMap::SettleTarget const & target) const
		{
			return std::find(m_kept.begin(), m_kept.end(), target.m_pos) != m_kept.end();
		}

		std::vector<MapPoint> const & m_kept;
	};
}

void SettleMap::GetSettleTargets(const PLAYER_INDEX &playerId,
                                 SettleMap::SettleTargetList & targets,
                                 std::vector<MapPoint> const & kept) const
{
	Player *player_ptr = g_player[playerId];
	Assert(player_ptr);
	if(!player_ptr)
		return;

	SettleTarget settle_target;

	sint32 settle_threshold = 0;
	(void) Diplomat::GetDiplomat(playerId).GetCurrentStrategy().GetMinSettleScore(settle_threshold);

	sint32 numTerrain = g_theTerrainDB->NumRecords();
	bool* settleTerrainTypes = new bool[numTerrain];
	std::fill(settleTerrainTypes, settleTerrainTypes + numTerrain, false);

	bool noSettleUnits = true;

	Assert(player_ptr->m_all_units);
	for(sint32 i = 0; i < player_ptr->m_all_units->Num(); ++i)
	{
		const UnitRecord* rec = player_ptr->m_all_units->Access(i).GetDBRec();

		CanUnitRecordSettle(rec, settleTerrainTypes, noSettleUnits);
	}

	if(noSettleUnits && !g_graphicsOptions->IsCellTextOn())
	{
		delete [] settleTerrainTypes;
		return;
	}

	MapPoint rc_pos;
	for(rc_pos.x = 0; rc_pos.x < g_theWorld->GetWidth(); rc_pos.x++)
	{
		for(rc_pos.y = 0; rc_pos.y < g_theWorld->GetHeight(); rc_pos.y++)
		{
			settle_target.m_value = GetValue(rc_pos, playerId);
			settle_target.m_pos = rc_pos;

			if(g_graphicsOptions->IsCellTextOn())
			{
				char buf[16];
				sprintf(buf, "*%4.0f*", settle_target.m_value);
				g_graphicsOptions->AddTextToCell(rc_pos, buf, 255, playerId);
			}

			if(!CanSettlePos(rc_pos))
				continue;

			if(settle_target.m_value <= settle_threshold)
			{
				if(g_graphicsOptions->IsCellTextOn())
				{
					char buf[16];
					sprintf(buf, "(%4.0f)", settle_target.m_value);
					g_graphicsOptions->AddTextToCell(rc_pos, buf, 255, playerId);
				}

				continue;
			}

			if(g_graphicsOptions->IsCellTextOn())
			{
				char buf[16];
				sprintf(buf, "%4.0f", settle_target.m_value);
				g_graphicsOptions->AddTextToCell(rc_pos, buf, 200, playerId);
			}

			if(!settleTerrainTypes[g_theWorld->GetTerrainType(rc_pos)])
				continue;

			if(!noSettleUnits) // The condition should be superflous
			{
				targets.push_back(settle_target);
			}
		}
	}

	delete [] settleTerrainTypes;

	if(targets.empty())
	{
		return;
	}

	targets.sort(std::greater<SettleTarget>());

	// Sites settlers are heading to go first (still in value order among
	// themselves), so that the pass below keeps them and drops the tiles too
	// close to them. Before, a settler's site vanished from the list when a
	// tile next to it became a little better (fog lifting, a border growing),
	// and the settler was sent elsewhere: settlers turned back and forth and
	// took about 10 turns from being built to founding a city.
	if (!kept.empty())
	{
		std::stable_partition(targets.begin(), targets.end(), IsKeptTarget(kept));
	}

	sint16 max_water_cont = g_theWorld->GetMaxWaterContinent() - g_theWorld->GetMinWaterContinent();
	sint16 max_land_cont  = g_theWorld->GetMaxLandContinent () - g_theWorld->GetMinLandContinent ();

	std::vector<sint16> water_continent_count(max_water_cont, 0);
	std::vector<sint16>  land_continent_count(max_land_cont,  0);
	bool   is_land;
	sint16 cont;

	const StrategyRecord & strategy = Diplomat::GetDiplomat(playerId).GetCurrentStrategy();
	sint32 min_settle_distance = 0;
	(void) strategy.GetMinSettleDistance(min_settle_distance);

	SettleMap::SettleTargetList::iterator iter  = targets.begin();
	SettleMap::SettleTargetList::iterator tmp_iter;

	settle_target = *iter;  // non-emptyness verified before

	while(iter != targets.end())
	{
		g_theWorld->GetContinent(iter->m_pos, cont, is_land);

#ifdef _DEBUG
		if (is_land) {Assert(cont < max_land_cont);}
		else {Assert(cont < max_water_cont);}
#endif // _DEBUG
		Assert(cont >= 0);

		if(
		      ( is_land && ( land_continent_count[cont] >= k_targets_per_continent))
		   || (!is_land && (water_continent_count[cont] >= k_targets_per_continent))
		  )
		{
			iter = targets.erase(iter);
		}
		else
		{
			if(HasCityInSettleDistance(iter->m_pos, min_settle_distance))
			{
				iter = targets.erase(iter);
				continue;
			}

			for(tmp_iter = targets.begin(); tmp_iter != iter; ++tmp_iter)
			{
				if(MapPoint::GetSquaredDistance(iter->m_pos, tmp_iter->m_pos) <
				   (min_settle_distance * min_settle_distance)
				  )
				{
					break;
				}
			}

			if(tmp_iter == iter)
			{
				++iter;
			}
			else
			{
				iter = targets.erase(iter);
				continue;
			}

			if(is_land)
			{
				if (land_continent_count[cont] == 0)
				{
					iter->m_value += 2;
				}
				land_continent_count[cont]++;
			}
			else
			{
				if (water_continent_count[cont] == 0)
				{
					iter->m_value += 2;
				}
				water_continent_count[cont]++;
			}
		}
	}

	targets.sort(std::greater<SettleTarget>());
}

bool SettleMap::HasCityInSettleDistance(const MapPoint & pos, sint32 min_settle_distance) const
{
	RadiusIterator it(pos, min_settle_distance);

	for(it.Start(); !it.End(); it.Next())
	{
		const Cell * cell = g_theWorld->GetCell(it.Pos());
	//	if(g_player[playerId]->IsExplored(it.Pos()) && cell->HasCity()) // Logically correct, but not so nice
		if(cell->HasCity())
		{
			return true;
		}
	}

	return false;
}

void SettleMap::CanUnitRecordSettle(const UnitRecord* rec, bool* settleTerrainTypes, bool &noSettleUnits) const
{
	Assert(rec);
	if(!rec) return;

	if(rec->GetNumCanSettleOn() > 0)
	{
		for (sint32 j = 0; j < rec->GetNumCanSettleOn(); ++j)
		{
			settleTerrainTypes[rec->GetCanSettleOnIndex(j)] = true;
			noSettleUnits = false;
		}
	}
	else
	{
		for(sint32 j = 0; j < g_theTerrainDB->NumRecords(); ++j)
		{
			const TerrainRecord* trec = g_theTerrainDB->Get(j);
			if(trec->GetMovementTypeLand()                                        && rec->GetSettleLand()
			|| trec->GetMovementTypeMountain()                                    && rec->GetSettleMountain()
			||(trec->GetMovementTypeSea() || trec->GetMovementTypeShallowWater()) && rec->GetSettleWater()
			|| trec->GetMovementTypeSpace()                                       && rec->GetSettleSpace()
			){
				settleTerrainTypes[j] = true;
				noSettleUnits = false;
			}
		}
	}
}

bool SettleMap::CanSettlePos(const MapPoint & rc_pos) const
{
	return m_settleValues.GetGridValue(rc_pos) > 0.0;
}

double SettleMap::GetValue(const MapPoint &rc_pos) const
{
	return m_settleValues.GetGridValue(rc_pos);
}
