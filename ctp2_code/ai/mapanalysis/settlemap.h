//----------------------------------------------------------------------------
//
// Project      : Call To Power 2
// File type    : C++ header file
// Description  : Declarations for the SettleMap class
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
// - None
//
//----------------------------------------------------------------------------
//
// Modifications from the original Activision code:
//
// - Removed MS version specific code.
// - Standardised <list> import.
// - Moved settle_water argument inside SettleMap::GetSettleTargets. (May 20th 2006 Martin Gühmann)
// - Removed m_invalidCells, cells not suited for settling have a value of
//   zero. (03-Jan-2018 Martin Gühmann)
//
//----------------------------------------------------------------------------

#if defined(HAVE_PRAGMA_ONCE)
#pragma once
#endif

#ifndef __SETTLE_MAP_H__
#define __SETTLE_MAP_H__

#include <list>
#include <vector>

class SettleMap;

sint32 const    k_minimum_settle_city_size  = 2;
sint16 const    k_targets_per_continent     = 25;
size_t const    k_settle_best_tiles         = 8;    // tiles a young city works
// What a tile the player has not explored counts for in a site's value:
// about average good land (60 was tried too: fewer cities still).
double const    k_unknown_tile_value        = 90.0;
// How far into the fog a settle site may be (tiles from explored land).
sint32 const    k_settle_fog_margin         = 2;

#include "mapgrid.h"
#include "MapPoint.h"
#include "player.h"
#include "Unit.h"

class SettleMap
{
public:
	struct SettleTarget
	{
		SettleTarget()
		:   m_value (0.0),
		    m_pos   ()
		{ ; };

		bool operator<(const SettleTarget & rval) const { return ( m_value < rval.m_value ); }
		bool operator>(const SettleTarget & rval) const { return ( m_value > rval.m_value ); }

		double      m_value;
		MapPoint    m_pos;
	};

	typedef std::list<SettleTarget > SettleTargetList;

	static SettleMap s_settleMap;

	void Cleanup();
	void Initialize();

	void HandleCityGrowth(const Unit & city, sint32 oldSizeIndex);

	// kept: sites settlers are already on their way to. Each one still valid
	// stays a target ahead of better tiles near it, so that a settler is not
	// sent elsewhere when the best tile of an area moves by a step.
	void GetSettleTargets(const PLAYER_INDEX &player,
	                      SettleMap::SettleTargetList & targets,
	                      std::vector<MapPoint> const & kept = std::vector<MapPoint>()) const;

	bool HasSettleTargets(const PLAYER_INDEX &player, bool isWater) const;
	/// Settle targets the player knows (land or water), up to maxCount.
	sint32 CountSettleTargets(const PLAYER_INDEX &player, bool isWater, sint32 maxCount) const;

	bool CanSettlePos(const MapPoint & rc_pos) const;

	double GetValue(const MapPoint & rc_pos) const;

	/// The value of a site as the player knows it: 0 if the player has not
	/// explored the site itself, tiles it has not explored count
	/// k_unknown_tile_value. The AI uses this one, so it does not see land
	/// it has not explored.
	double GetValue(const MapPoint & rc_pos, const PLAYER_INDEX & player) const;

	/// The settle value of a site computed now from the map (not the stored
	/// one), for scenario tests (TestSettleValue).
	double ComputeSiteValue(const MapPoint & pos) const { return ComputeSettleValue(pos, Unit()); }
	/// The same as a player knows it (see GetValue).
	double ComputeSiteValue(const MapPoint & pos, const PLAYER_INDEX & player) const;

	/// What one tile is worth to a city founded nearby (see settlemap.cpp).
	static double TileValue(const MapPoint & pos);

	/// A tile within k_settle_fog_margin of the site is explored by the player.
	static bool IsNextToExplored(const MapPoint & pos, Player const * player_ptr);

private:
	SettleMap();

	double ComputeSettleValue(const MapPoint & pos, const Unit &city, PLAYER_INDEX player = -1) const;
	void CanUnitRecordSettle(const UnitRecord* rec, bool* settleTerrainTypes, bool &noSettleUnits) const;
	bool HasCityInSettleDistance(const MapPoint & pos, sint32 min_settle_distance) const;

	MapGrid<double> m_settleValues;
};

#endif
