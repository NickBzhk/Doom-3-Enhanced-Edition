// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace director::retry
{
constexpr int Capacity = 12;
constexpr int ReliefDeaths = 2;
constexpr int MaxDeaths = 3;
constexpr std::uint32_t ExpirySeconds = 30 * 60;
constexpr int ClearTimeMs = 12000;

struct Key
{
	int run = 0;
	unsigned int map = 0;

	bool operator==( const Key& other ) const { return run == other.run && map == other.map; }
};

struct Point
{
	float x = 0;
	float y = 0;
	float z = 0;

	bool Valid() const { return std::isfinite( x ) && std::isfinite( y ) && std::isfinite( z ); }

	float DistanceSquared( const Point& other ) const
	{
		const float dx = x - other.x;
		const float dy = y - other.y;
		return dx * dx + dy * dy;
	}

	bool Within( const Point& other, float radius, float height ) const
	{
		return std::abs( z - other.z ) <= height && DistanceSquared( other ) <= radius * radius;
	}
};

struct Entry
{
	Key key;
	Point position;
	int deaths = 0;
	std::uint32_t lastDeath = 0;

	bool Recent( std::uint32_t now ) const
	{
		return key.run > 0 && deaths > 0 && deaths <= MaxDeaths && position.Valid() &&
			lastDeath > 0 && now >= lastDeath && now - lastDeath < ExpirySeconds;
	}
};

struct Memory
{
	std::array<Entry, Capacity> entries = {};

	int Nearby( Key key, Point point, std::uint32_t now, int minimumDeaths = 1 ) const
	{
		int found = -1;
		float nearest = 0;
		for( int i = 0; i < Capacity; ++i )
		{
			const Entry& entry = entries[i];
			if( !( entry.key == key ) || entry.deaths < minimumDeaths || !entry.Recent( now ) ||
				!point.Within( entry.position, 256.0f, 96.0f ) ) continue;
			const float distance = point.DistanceSquared( entry.position );
			if( found >= 0 && distance >= nearest ) continue;
			found = i;
			nearest = distance;
		}
		return found;
	}

	int RecordDeath( Key key, Point point, std::uint32_t now )
	{
		if( key.run <= 0 || !point.Valid() || !now ) return 0;
		int slot = Nearby( key, point, now );
		if( slot >= 0 )
		{
			Entry& entry = entries[slot];
			if( entry.deaths < MaxDeaths ) ++entry.deaths;
			entry.lastDeath = now;
			return entry.deaths;
		}

		slot = 0;
		for( int i = 0; i < Capacity; ++i )
		{
			if( !entries[i].Recent( now ) )
			{
				slot = i;
				break;
			}
			if( entries[i].lastDeath < entries[slot].lastDeath ) slot = i;
		}
		entries[slot] = { key, point, 1, now };
		return 1;
	}

	bool Relief( Key key, Point point, std::uint32_t now ) const
	{
		return Nearby( key, point, now, ReliefDeaths ) >= 0;
	}
};

// A fresh or restored world starts unarmed. A dead player restored from a
// checkpoint cannot supply the living edge required for another failure.
struct Attempt
{
	bool wasAlive = false;
	int progress = -1;
	int clearSince = -1;

	bool ObserveLife( bool alive )
	{
		const bool died = wasAlive && !alive;
		wasAlive = alive;
		if( !alive )
		{
			progress = -1;
			clearSince = -1;
		}
		return died;
	}

	int Advance( Memory& memory, Key key, Point point, std::uint32_t wallTime, int gameTime, bool quiet )
	{
		if( !wasAlive || gameTime < 0 || !point.Valid() ) return -1;
		if( progress >= 0 && ( !( memory.entries[progress].key == key ) || !memory.entries[progress].Recent( wallTime ) ) )
		{
			progress = -1;
			clearSince = -1;
		}
		if( progress < 0 ) progress = memory.Nearby( key, point, wallTime );
		if( progress < 0 ) return -1;
		Entry& entry = memory.entries[progress];
		if( !quiet || point.Within( entry.position, 384.0f, 144.0f ) )
		{
			clearSince = -1;
			return -1;
		}
		if( clearSince < 0 || gameTime < clearSince ) clearSince = gameTime;
		if( gameTime - clearSince < ClearTimeMs ) return -1;

		const int remaining = --entry.deaths;
		if( !remaining ) entry = {};
		progress = -1;
		clearSince = -1;
		return remaining;
	}
};
}
