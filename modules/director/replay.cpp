// SPDX-License-Identifier: GPL-3.0-or-later
// Replay decisions with sampled inputs and modeled actors. No game assets or input events.
#include "schedule.h"

#include <array>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace director;

struct Record
{
	int ms;
	std::string tag;
	std::string line;

	bool Has( const std::string& key ) const
	{
		return line.find( " " + key + "=" ) != std::string::npos;
	}

	std::string Field( const std::string& key ) const
	{
		const auto pos = line.find( " " + key + "=" );
		if( pos == std::string::npos ) throw std::runtime_error( "Missing field " + key + " in " + tag );
		const auto first = pos + key.size() + 2;
		return line.substr( first, line.find_first_of( " \t\r", first ) - first );
	}

	int Number( const std::string& key ) const { return std::stoi( Field( key ) ); }
	float Value( const std::string& key ) const { return std::stof( Field( key ) ); }
};

struct Chapter
{
	Record start;
	std::vector<Record> trace;
};

struct Scenario
{
	int misses; // Negative means all attempts fail.
	int lifetime;
	int powerStart;
	int powerEnd;
	bool depleted;
	int boostRemote = 0;
	int boostArrivalMs = 750;
	int outdoorAirMs = -1;
	int outdoorTravelMs = 0;
	int priorAuthored = 0;
	int roleWeightLimit = 0;
	bool transferAir = false;
};

struct Counts
{
	int plans = 0;
	int attempts = 0;
	int accepted = 0;
	int groups = 0;
	int challenges = 0;
	int flow = 0;
	int boosted = 0;
	int weight = 0;
	int surgeWeight = 0;
	int exterior = 0;
	int exteriorGroups = 0;
	int placementRejected = 0;
	int arrivalRejected = 0;
	int peakLive = 0;
	int peakLocal = 0;
	int firstMs = -1;
};

bool Area( const Record& record ) { return record.tag.compare( 0, 5, "area=" ) == 0; }

bool Observation( const Record& record )
{
	return record.tag == "sample" || record.tag == "kill" || Area( record );
}

void ReadSample( const Record& record, int version, bool depleted, Inputs& in, bool& fighting, int& threats, int& powerUntil )
{
	in.health = std::clamp( record.Value( "hp" ) / 100, 0.0f, 1.0f );
	in.armor = std::clamp( record.Value( "armor" ) / 100, 0.0f, 1.0f );
	in.usableAmmo = depleted ? 0 : record.Value( "ammo" );
	in.pooled = depleted ? 0 : ( version >= 3 ? record.Value( "pool" ) : in.usableAmmo );
	in.recentDamage = record.Value( "damage" );
	fighting = record.Number( "combat" ) != 0;
	in.safe = record.Number( "safe" ) != 0;
	in.advancing = record.Number( "progress" ) != 0;
	in.recentSpeed = record.Value( "speed" );
	in.sprintFraction = record.Value( "sprint" );
	threats = fighting ? 1 : 0;
	if( version >= 3 )
	{
		powerUntil = record.ms + record.Number( "boost" );
		const int live = record.Number( "live" );
		const int remote = version >= 6 ? record.Number( "remote" ) : 0;
		// Engaged includes authored actors and an unknown number of nearby Director actors.
		threats = std::max( 0, record.Number( "engaged" ) - ( live - remote ) );
	}
	if( version >= 5 )
	{
		in.melee = record.Number( "melee" ) != 0;
		in.heavy = record.Number( "heavy" ) != 0;
		in.firepower = depleted ? 0 : record.Value( "firepower" );
		in.rangedNeed = record.Value( "need" );
	}
	if( version >= 7 )
	{
		in.arena = record.Number( "arena" ) != 0;
		in.escort = record.Number( "escort" ) != 0;
		in.healing = record.Number( "healing" ) != 0;
		in.outdoor = record.Number( "outdoor" ) != 0;
		in.airMs = record.Number( "air" );
		in.airTravelMs = record.Number( "retreatMs" );
	}
	if( version >= 6 )
	{
		in.dialogue = record.Number( "dialogue" ) != 0;
		in.retryRelief = record.Number( "relief" ) != 0;
	}
}

Counts Replay( const Chapter& chapter, const Scenario& test, int seed )
{
	const Record& start = chapter.start;
	const auto& records = chapter.trace;
	const int version = start.Number( "version" );
	const int chapterNumber = start.Has( "chapter" ) ? start.Number( "chapter" ) : 0;
	const int opening = start.ms + ( start.Has( "opening" ) ? start.Number( "opening" ) : OpeningRest( 0 ) );
	const auto first = std::find_if( records.begin(), records.end(), []( const Record& r ) { return r.tag == "sample"; } );
	const auto last = std::find_if( records.rbegin(), records.rend(), []( const Record& r ) { return r.tag == "sample"; } );
	if( first == records.end() || first->ms >= last->ms ) throw std::runtime_error( "Expected at least two samples" );
	Inputs in;
	History history;
	if( start.Has( "mastery" ) ) history.mastery = start.Value( "mastery" );
	history.authored = test.priorAuthored;
	Schedule plan;
	plan.random = seed;
	plan.ready = opening;
	in.baselineSpeed = 140;
	in.originalWeight = start.Value( "weight" );
	struct Actor
	{
		int until = 0;
		int arrives = 0;
		int wave = 0;
	};
	std::array<Actor, 8> actors{};
	int wave = 0;
	bool fighting = false;
	int threats = 0, powerUntil = 0;
	bool priorBoost = false, recordedSafe = false;
	Counts counts;
	auto cursor = records.begin();
	for( int now = first->ms; now <= last->ms; now += 250 )
	{
		while( cursor != records.end() && cursor->ms <= now )
		{
			const Record& record = *cursor++;
			if( record.tag == "kill" && !record.Number( "owned" ) )
			{
				// A real Berserk kill remains non-training even in the depletion control.
				const bool boost = version == 2 ? record.ms >= test.powerStart && record.ms < test.powerEnd :
					record.Has( "boost" ) ? record.Number( "boost" ) > 0 : record.ms < powerUntil;
				history.Kill( record.ms, false, boost, in.recentDamage );
			}
			else if( record.tag == "sample" )
			{
				ReadSample( record, version, test.depleted, in, fighting, threats, powerUntil );
				recordedSafe = in.safe;
			}
			else if( Area( record ) )
			{
				in.advancing = true;
				in.backtracking = record.Number( "revisit" ) != 0;
			}
		}
		if( chapterNumber ) in.phase = ChapterPhase( chapterNumber, history.authored );
		in.berserkMs = test.depleted ? 0 : std::max( 0, ( version == 2 && now >= test.powerStart ? test.powerEnd : powerUntil ) - now );
		if( in.berserkMs && !priorBoost ) in.surgeSpent = 0;
		priorBoost = in.berserkMs > 0;
		// The separate sensitivity run assumes two remote blockers for the observed
		// boost window. V6 did not classify the two historical survivors as remote then.
		in.remote = in.berserkMs > 0 ? test.boostRemote : 0;
		in.live = in.remote;
		int inContact = 0;
		for( Actor& actor : actors )
		{
			if( actor.until && now >= actor.until )
			{
				history.Kill( now, true );
				if( actor.wave == wave && test.lifetime <= 6500 ) in.waveKill = true;
				actor = {};
			}
			if( actor.until )
			{
				++in.live;
				inContact += now >= actor.arrives;
			}
		}
		if( test.transferAir )
		{
			// Sensitivity only. V6 did not record air or a reason for unsafe.
			// Use the player's two reported crossings bracketed by airlock samples.
			const int entered = now >= 575000 ? 575000 : 7500;
			in.outdoor = now >= entered && ( now < 28500 || entered == 575000 );
			in.airMs = test.outdoorAirMs - ( now - entered );
			in.airTravelMs = test.outdoorTravelMs;
			in.safe = in.outdoor || recordedSafe;
		}
		else if( test.outdoorAirMs >= 0 )
		{
			// Entirely synthetic, two crossings with fresh air between them.
			in.outdoor = now < 20000 || now >= 30000;
			in.airMs = std::max( 0, test.outdoorAirMs - ( now >= 30000 ? now - 30000 : now ) );
			in.airTravelMs = test.outdoorTravelMs;
			in.safe = in.outdoor;
		}
		in.reservedWeight = history.Reserve( in.originalWeight, !in.outdoor && plan.crossings == 1 );
		in.cooldownReady = ( now >= opening || in.outdoor ) && !in.Full();
		in.activeCombat = fighting || inContact;
		in.engaged = threats + inContact;
		// V6 only records the final safety flag, so the hold reason is unknowable.
		in.transient = !in.safe;
		in.recentCombat += ( float( in.activeCombat ) - in.recentCombat ) * 0.25f / ( in.activeCombat ? 5 : 20 );
		in.baselineSpeed += ( std::clamp( in.recentSpeed, 65.0f, 280.0f ) - in.baselineSpeed ) / 240;
		in.retreating = in.recentDamage > 0.15f && in.sprintFraction > 0.45f;
		in.exploring = !in.backtracking && in.recentSpeed < in.baselineSpeed * 0.75f;
		history.Observe( in, now );
		in.wandererWeight = plan.Cost( in );
		const Step step = plan.Tick( now, in );
		if( step == Step::Wait || step == Step::Cancel ) continue;
		if( step == Step::Plan )
		{
			++counts.plans;
			++wave;
			if( plan.Wave() ) in.waveKill = false;
		}
		if( step == Step::Cue ) plan.Draw();
		if( step == Step::Attempt )
		{
			if( ( now < opening && !plan.exterior && !plan.boosted ) || !in.safe || in.Protected() || Distressed( in ) || in.Full() ||
				( plan.exterior && !ExteriorReady( in ) ) ||
				!detail::FitsBudget( in, in.wandererWeight ) || ( !plan.Wave() && !EventAllowed( plan.pending, in ) ) )
				throw std::runtime_error( "Unsafe timing at " + std::to_string( now ) + " ms" );
			++counts.attempts;
			plan.Draw();
			// Replace geometry and travel with explicit assumptions. Keep at least
			// four seconds of usable boost after the estimated first contact.
			const int arrival = plan.boosted ? test.boostArrivalMs : 0;
			const bool tooLate = plan.boosted && in.berserkMs - arrival < 4000;
			const bool placed = !tooLate && test.misses >= 0 && plan.attempts >= test.misses;
			counts.arrivalRejected += tooLate;
			counts.placementRejected += !tooLate && !placed;
			if( placed )
			{
				if( plan.Wave() )
				{
					if( !plan.delivered )
					{
						if( plan.intent == Intent::Challenge ) ++counts.challenges;
						else ++counts.flow;
					}
					if( plan.delivered == 1 ) ++counts.groups;
					if( plan.boosted ) ++counts.boosted;
				}
				++counts.accepted;
				counts.exterior += plan.exterior;
				counts.exteriorGroups += plan.exterior && !plan.delivered;
				if( counts.firstMs < 0 ) counts.firstMs = now;
				counts.peakLive = std::max( counts.peakLive, in.live + 1 );
				counts.peakLocal = std::max( counts.peakLocal, in.Local() + 1 );
				auto actor = std::find_if( actors.begin(), actors.end(), []( const Actor& a ) { return !a.until; } );
				if( actor == actors.end() ) throw std::runtime_error( "No model actor slot" );
				*actor = { now + arrival + test.lifetime, now + arrival, plan.Wave() ? wave : -1 };
				const int estimatedWeight = int( in.wandererWeight );
				const int chargedWeight = !plan.boosted && test.roleWeightLimit ?
					std::min( estimatedWeight, test.roleWeightLimit ) : estimatedWeight;
				if( plan.boosted ) in.surgeSpent += chargedWeight;
				else in.addedWeight += chargedWeight;
				if( in.addedWeight > detail::Allowance( in.originalWeight ) || in.surgeSpent > detail::SurgeAllowance ||
					in.live + 1 > int( actors.size() ) )
					throw std::runtime_error( "Modeled delivery exceeded its budget or actor capacity" );
			}
			plan.Result( now, placed );
		}
		if( plan.pending == Event::Quiet )
		{
			in.advancing = false;
			history.follow = false;
		}
	}
	counts.weight = int( in.addedWeight );
	counts.surgeWeight = in.surgeSpent;
	return counts;
}

std::vector<Record> Read( const char* path )
{
	std::ifstream log( path );
	if( !log ) throw std::runtime_error( "Cannot open Director log" );
	std::vector<Record> records;
	for( std::string line; std::getline( log, line ); )
	{
		std::istringstream row( line );
		Record record;
		if( !( row >> record.ms >> record.tag ) ) continue;
		record.line = line;
		records.push_back( record );
	}
	return records;
}

Chapter SingleChapter( const std::vector<Record>& input )
{
	Chapter chapter{};
	Record header{};
	for( const Record& record : input )
	{
		if( record.tag == "start" && chapter.start.tag.empty() )
		{
			chapter.start = record;
			chapter.start.line += " " + header.line;
		}
		else if( record.tag == "chapter" ) header = record;
		else if( record.tag == "restore" || record.tag == "start" )
			throw std::runtime_error( "Select one fresh run without restores" );
		else if( Observation( record ) ) chapter.trace.push_back( record );
	}
	if( chapter.start.tag.empty() || ( !chapter.trace.empty() && chapter.trace.front().ms < chapter.start.ms ) )
		throw std::runtime_error( "Expected a start and samples" );
	const int version = chapter.start.Number( "version" );
	if( version < 2 || version > PilotVersion ) throw std::runtime_error( "Unsupported pilot trace version" );
	return chapter;
}

struct Segment
{
	size_t first;
	size_t last;
	Record start;
};

std::vector<Segment> Segments( const std::vector<Record>& input )
{
	std::vector<Segment> result;
	Record header{};
	for( size_t i = 0; i < input.size(); ++i )
	{
		if( input[i].tag == "chapter" ) header = input[i];
		if( input[i].tag != "start" || header.tag.empty() ) continue;
		if( !result.empty() ) result.back().last = i;
		result.push_back( { i + 1, input.size(), input[i] } );
		result.back().start.line += " " + header.line;
		header = {};
	}
	return result;
}

std::vector<Chapter> Campaign( const std::vector<Record>& input )
{
	const auto segments = Segments( input );
	// The local fixture starts EnPro unarmed, launches a warm-up map, then restores the equipped slot.
	if( segments.size() < 7 || segments[0].start.Number( "chapter" ) != 9 || segments[1].start.Number( "chapter" ) != 9 )
		throw std::runtime_error( "Expected the v6 EnPro campaign log with both starts" );
	const int run = segments[0].start.Number( "run" );
	std::vector<Chapter> chapters;
	for( int number = 9; number <= 14; ++number )
	{
		const Segment& segment = segments[number - 8];
		const Record& start = number == 9 ? segments[0].start : segment.start;
		if( start.Number( "chapter" ) != number || start.Number( "run" ) != run ||
			start.Number( "version" ) != 6 || start.Number( "mode" ) != 2 ||
			start.Number( "skill" ) != 2 || start.Number( "carried" ) != int( number > 9 ) )
			throw std::runtime_error( "Expected consecutive chapters of the equipped v6 Veteran run" );
		if( number == 14 ) break;

		Chapter chapter{ start, {} };
		bool equipped = number > 9;
		bool rewound = false;
		for( size_t i = segment.first; i < segment.last; ++i )
		{
			const Record& record = input[i];
			if( record.tag == "restore" )
			{
				if( record.Number( "run" ) != run || record.Number( "chapter" ) != number )
					throw std::runtime_error( "Restore belongs to a different run or chapter" );
				if( !equipped && record.ms == 1683 && record.Number( "random" ) == start.Number( "seed" ) )
					equipped = true;
				else if( number == 10 && record.ms == 132700 && !rewound )
				{
					rewound = true;
					// Keep observations at the checkpoint time from the restored branch, if present.
					while( !chapter.trace.empty() && chapter.trace.back().ms >= record.ms ) chapter.trace.pop_back();
				}
				else throw std::runtime_error( "Unexpected restore in the completed campaign" );
			}
			else if( equipped && ( Observation( record ) || record.tag == "spawn" ) )
			{
				if( !chapter.trace.empty() && chapter.trace.back().ms > record.ms )
					throw std::runtime_error( "Nonmonotonic campaign timeline" );
				chapter.trace.push_back( record );
			}
		}
		if( !equipped || ( number == 10 && !rewound ) || chapter.trace.empty() )
			throw std::runtime_error( "Expected equipped EnPro and the retained Communications Transfer branch" );
		chapters.push_back( chapter );
	}
	return chapters;
}

// The continuation's first start is a warm-up. Its weight is valid for
// the same map and difficulty, but the restored run owns the observations.
std::vector<Chapter> MonorailRun( const std::vector<Record>& input )
{
	std::vector<Chapter> chapters;
	int run = 0;
	for( const Segment& segment : Segments( input ) )
	{
		const auto& start = segment.start;
		const int number = start.Number( "chapter" );
		if( start.Number( "version" ) != 7 || start.Number( "mode" ) != 2 || start.Number( "skill" ) != 2 )
			throw std::runtime_error( "Expected a v7 Veteran pilot" );
		bool active = start.Number( "carried" ) != 0;
		if( active )
		{
			if( !run || start.Number( "run" ) != run || number != 14 + int( chapters.size() ) )
				throw std::runtime_error( "Unrelated or missing chapter" );
			if( number == 18 ) return chapters;
			chapters.push_back( { start, {} } );
		}
		for( size_t i = segment.first; i < segment.last; ++i )
		{
			const Record& row = input[i];
			if( row.tag == "restore" )
			{
				if( !run )
				{
					if( number != 14 || row.Number( "run" ) <= 0 || row.Number( "spent" ) || row.Number( "saved" ) ||
						row.Field( "plan" ) != "quiet" ) throw std::runtime_error( "Expected the unspent Monorail checkpoint" );
					run = row.Number( "run" );
					// Discard the warm-up seed, opening and skill estimate.
					Record header{ row.ms, "start", "start version=7 chapter=14 map=maps/game/monorail weight=" +
						start.Field( "weight" ) + " seed=" + row.Field( "random" ) };
					chapters.push_back( { header, {} } );
				}
				if( number != chapters.back().start.Number( "chapter" ) || row.Number( "chapter" ) != number ||
					row.Number( "run" ) != run || row.Number( "version" ) != 7 || row.Number( "mode" ) != 2 || row.Number( "skill" ) != 2 )
					throw std::runtime_error( "Mismatched restore" );
				auto& trace = chapters.back().trace;
				while( !trace.empty() && trace.back().ms > row.ms ) trace.pop_back();
				active = true;
			}
			else if( active && ( Observation( row ) || row.tag == "spawn" || row.tag.compare( 0, 7, "choice=" ) == 0 ) )
			{
				auto& chapter = chapters.back();
				if( !chapter.trace.empty() && chapter.trace.back().ms > row.ms )
					throw std::runtime_error( "Time moved backwards without a restore" );
				if( number == 14 && row.tag == "sample" && !chapter.start.Has( "mastery" ) )
					chapter.start.line += " mastery=" + row.Field( "mastery" ) + " strain=" + row.Field( "strain" );
				if( number == 14 && !chapter.start.Has( "opening" ) &&
					( row.tag.compare( 0, 7, "choice=" ) == 0 || ( row.tag == "sample" && row.Number( "ready" ) ) ) )
					chapter.start.line += " opening=" + std::to_string( row.ms - chapter.start.ms );
				chapter.trace.push_back( row );
			}
		}
	}
	throw std::runtime_error( "Expected four completed chapters through Delta Labs Sector 2B" );
}

void PrintObserved( const Chapter& chapter )
{
	int samples = 0, additions = 0, ownedKills = 0, authoredKills = 0, boostedKills = 0, thin = 0, crisis = 0;
	int first = -1, last = -1, minHp = std::numeric_limits<int>::max();
	float minPool = 1;
	for( const Record& record : chapter.trace )
	{
		if( record.tag == "sample" )
		{
			++samples;
			if( first < 0 ) first = record.ms;
			last = record.ms;
			thin += record.Value( "pool" ) < ThinReserve;
			crisis += record.Number( "crisis" ) != 0;
			minHp = std::min( minHp, record.Number( "hp" ) );
			minPool = std::min( minPool, record.Value( "pool" ) );
		}
		else if( record.tag == "spawn" ) ++additions;
		else if( record.tag == "kill" )
		{
			const bool owned = record.Number( "owned" ) != 0;
			ownedKills += owned;
			authoredKills += !owned;
			boostedKills += !owned && record.Number( "boost" ) > 0;
		}
	}
	const Record& start = chapter.start;
	std::cout << "observed_v" << start.Number( "version" ) << " map=" << start.Field( "map" ) << " samples=" << samples << " first_sample_ms=" << first
		<< " last_sample_ms=" << last << " opening_ms=" << start.Number( "opening" )
		<< " incoming_mastery=" << start.Value( "mastery" ) << " incoming_strain=" << start.Value( "strain" )
		<< " authored_weight=" << start.Number( "weight" ) << " additions=" << additions
		<< " owned_kills=" << ownedKills << " authored_kills=" << authoredKills << " boosted_authored_kills=" << boostedKills
		<< " min_hp=" << minHp << " min_pool=" << minPool << " thin_samples=" << thin << " crisis_samples=" << crisis << '\n';
}

struct Range
{
	int min = std::numeric_limits<int>::max();
	int max = std::numeric_limits<int>::min();
	void Add( int value ) { min = std::min( min, value ); max = std::max( max, value ); }
};

std::ostream& operator<<( std::ostream& out, const Range& range )
{
	if( range.min > range.max ) return out << '-';
	return out << range.min << ".." << range.max;
}

struct Summary
{
	Range attempts, accepted, groups, weight, surgeWeight, firstMs, peakLive, peakLocal;
	Range boosted, exterior, exteriorGroups, placementRejected, arrivalRejected;
	void Add( const Counts& counts )
	{
		attempts.Add( counts.attempts );
		accepted.Add( counts.accepted );
		groups.Add( counts.groups );
		weight.Add( counts.weight );
		surgeWeight.Add( counts.surgeWeight );
		peakLive.Add( counts.peakLive );
		peakLocal.Add( counts.peakLocal );
		boosted.Add( counts.boosted );
		exterior.Add( counts.exterior );
		exteriorGroups.Add( counts.exteriorGroups );
		placementRejected.Add( counts.placementRejected );
		arrivalRejected.Add( counts.arrivalRejected );
		if( counts.firstMs >= 0 ) firstMs.Add( counts.firstMs );
	}
};

void Report( const Summary& summary )
{
	std::cout << " attempts=" << summary.attempts << " additions=" << summary.accepted << " groups=" << summary.groups
		<< " boosted=" << summary.boosted << " ordinary_weight=" << summary.weight << " surge_weight=" << summary.surgeWeight
		<< " peak_live=" << summary.peakLive << " peak_local=" << summary.peakLocal << " first_delivery_ms=" << summary.firstMs
		<< " placement_rejections=" << summary.placementRejected << " arrival_rejections=" << summary.arrivalRejected;
}

void BoostSensitivity( const Chapter& chapter )
{
	for( int arrival : { 750, 8000, 30000 } )
	{
		const Scenario test{ 2, 5500, 0, 0, false, 2, arrival };
		Summary summary;
		for( unsigned i = 0; i < 32; ++i )
		{
			const int seed = i == 0 ? chapter.start.Number( "seed" ) : ChapterSeed( i, 10 );
			const Counts counts = Replay( chapter, test, seed );
			if( arrival == 30000 && counts.boosted ) throw std::runtime_error( "Surge reached a player after the modeled window" );
			summary.Add( counts );
		}
		if( arrival == 750 && summary.boosted.min <= 0 )
			throw std::runtime_error( "No surge with two simulated remote survivors and prompt arrival" );
		std::cout << "sensitivity map=maps/game/commoutside context=recorded-boost-assumed-remote-survivors"
			<< " remote=2 lifetime_ms=" << test.lifetime << " arrival_ms=" << test.boostArrivalMs << " misses=2";
		Report( summary );
		std::cout << '\n';
	}
}

void TransferSensitivity( const Chapter& chapter )
{
	for( int air : { 8000, 28000 } )
	{
		Scenario test{ 2, 5500, 0, 0, false };
		test.transferAir = true;
		test.outdoorAirMs = air;
		test.outdoorTravelMs = 5500;
		Summary result;
		for( unsigned i = 0; i < 32; ++i )
		{
			const int seed = i ? ChapterSeed( i, 10 ) : chapter.start.Number( "seed" );
			const Counts counts = Replay( chapter, test, seed );
			if( counts.exteriorGroups > 2 || ( air == 8000 && counts.exterior ) )
				throw std::runtime_error( "Crossing safety or repeat limit failed" );
			result.Add( counts );
		}
		if( air == 28000 && result.exteriorGroups.min < 2 )
			throw std::runtime_error( "Return crossing lost its budget on the five-map comparison" );
		std::cout << "sensitivity map=maps/game/commoutside context=assumed-crossings-grounded air_ms=" << air
			<< " retreat_ms=5500 encounters=" << result.exteriorGroups << " additions=" << result.exterior << '\n';
	}
}

void ExteriorSensitivity()
{
	Chapter chapter{ { 0, "start", "0 start version=6 chapter=10 opening=15000 weight=251" }, {} };
	for( int now = 0; now <= 45000; now += 1000 )
	{
		chapter.trace.push_back( { now, "sample", " sample hp=100 armor=100 ammo=0.75 pool=0.35 firepower=6000"
			" need=0 boost=0 heavy=0 melee=0 damage=0 combat=0 safe=1 progress=1 speed=120 sprint=0 live=0 engaged=0"
			" remote=0 dialogue=0 relief=0" } );
	}
	for( const auto& test : { Scenario{ 0, 5500, 0, 0, false, 0, 0, 28000, 5500 },
		Scenario{ 0, 5500, 0, 0, false, 0, 0, 28000, 5500, 48 },
		Scenario{ 0, 5500, 0, 0, false, 0, 0, 8000, 8000, 48 },
		Scenario{ -1, 5500, 0, 0, false, 0, 0, 28000, 5500, 48 } } )
	{
		Range additions, encounters, rejected;
		for( unsigned i = 1; i <= 32; ++i )
		{
			const Counts counts = Replay( chapter, test, ChapterSeed( i, 10 ) );
			if( counts.exteriorGroups > 2 || ( ( test.outdoorAirMs == 8000 || test.misses < 0 ) && counts.accepted ) )
				throw std::runtime_error( "Synthetic air, placement or excursion limit failed" );
			additions.Add( counts.exterior );
			encounters.Add( counts.exteriorGroups );
			rejected.Add( counts.placementRejected );
		}
		if( test.outdoorAirMs == 28000 && test.misses == 0 && encounters.min != ( test.priorAuthored ? 2 : 1 ) )
			throw std::runtime_error( "No exterior delivery in the synthetic sufficient-air control" );
		std::cout << "synthetic context=exterior-only-no-v6-air-or-position-evidence crossings=2 air_ms=" << test.outdoorAirMs
			<< " retreat_ms=" << test.outdoorTravelMs << " prior_authored=" << test.priorAuthored
			<< " misses=" << ( test.misses < 0 ? "all" : "0" )
			<< " additions=" << additions << " encounters=" << encounters << " placement_rejections=" << rejected << '\n';
	}
}

void CampaignReplay( const std::vector<Chapter>& chapters )
{
	const bool legacy = chapters.front().start.Number( "version" ) == 6;
	std::cout << ( legacy ? "scope=v6-equipped-enpro-through-recycling2 restore_rollback_ms=132700" :
		"scope=v7-monorail-through-delta2b first_opening=estimated-from-first-ready-or-choice" )
		<< " model_weight_fraction=" << detail::MaxAddedWeightFraction << " seeds=32 first_seed=recorded read_interval_ms=250\n";
	for( const auto& chapter : chapters )
	{
		PrintObserved( chapter );
		const auto& start = chapter.start;
		for( const auto& test : { Scenario{ 0, 5500, 0, 0, false }, Scenario{ 2, 5500, 0, 0, false },
			Scenario{ 0, 9500, 0, 0, false }, Scenario{ 2, 9500, 0, 0, false }, Scenario{ 2, 90000, 0, 0, false },
			Scenario{ 2, 5500, 0, 0, false, 0, 750, -1, 0, 0, 3 },
			Scenario{ -1, 5500, 0, 0, false }, Scenario{ 0, 5500, 0, 0, true } } )
		{
			Summary summary;
			for( unsigned i = 0; i < 32; ++i )
			{
				const int seed = i == 0 ? start.Number( "seed" ) : ChapterSeed( i, start.Number( "chapter" ) );
				const Counts counts = Replay( chapter, test, seed );
				if( ( test.depleted || test.misses < 0 ) && ( counts.accepted || counts.weight ) )
					throw std::runtime_error( "Negative control delivered pressure" );
				if( test.misses == 0 && !test.depleted && !counts.accepted )
					throw std::runtime_error( "Positive placement control found no opportunity" );
				summary.Add( counts );
			}
			std::cout << "modeled map=" << start.Field( "map" ) << " ammo=" << ( test.depleted ? "depleted-no-boost" : "trace" )
				<< " lifetime_ms=" << test.lifetime << " misses=" << ( test.misses < 0 ? "all" : std::to_string( test.misses ) )
				<< " boost_arrival_ms=" << test.boostArrivalMs
				<< " ordinary_actor_weight=" << ( test.roleWeightLimit ? "light-3" : "schedule-upper-bound" );
			Report( summary );
			std::cout << '\n';
		}
		if( start.Number( "chapter" ) == 10 )
		{
			BoostSensitivity( chapter );
			TransferSensitivity( chapter );
		}
	}
	if( legacy ) ExteriorSensitivity();
	std::cout << "limits=sample-hold;recorded-safety-kept;play-state-held-fixed;placements-and-lifetimes-modeled;"
		"no-paths-or-roster;no-reconstructed-doors-pickups-or-new-player-outcomes\n";
}

void SingleReplay( const Chapter& chapter, const Scenario& test, int seed )
{
	const Counts counts = Replay( chapter, test, seed );
	std::cout << "seed=" << seed << " ammo=" << ( test.depleted ? "low" : "trace" )
		<< " boost_start=" << test.powerStart << " lifetime=" << test.lifetime << " misses=" << test.misses
		<< " plans=" << counts.plans << " attempts=" << counts.attempts << " modeled=" << counts.accepted
		<< " groups=" << counts.groups << " challenge=" << counts.challenges << " flow=" << counts.flow
		<< " boosted=" << counts.boosted << " weight=" << counts.weight << '\n';
}
}

int main( int argc, char** argv )
try
{
	if( argc == 3 && std::string( argv[1] ) == "--v7-monorail" )
	{
		CampaignReplay( MonorailRun( Read( argv[2] ) ) );
		return 0;
	}
	if( argc == 3 && std::string( argv[1] ) == "--v6-enpro-campaign" )
	{
		CampaignReplay( Campaign( Read( argv[2] ) ) );
		return 0;
	}
	if( argc < 2 || argc > 5 || argc == 4 )
		throw std::runtime_error( "Usage: replay director.log [seed [boostStartMs boostEndMs]] | replay --v6-enpro-campaign|--v7-monorail director.log" );
	const Chapter chapter = SingleChapter( Read( argv[1] ) );
	const int seed = argc >= 3 ? std::stoi( argv[2] ) : chapter.start.Number( "seed" );
	const int start = argc == 5 ? std::stoi( argv[3] ) : 0;
	const int end = argc == 5 ? std::stoi( argv[4] ) : 0;
	if( argc == 5 && ( chapter.start.Number( "version" ) != 2 || start < 0 || start >= end ) )
		throw std::runtime_error( "Invalid v2 boost interval" );
	const auto count = [ & ]( const char* tag ) {
		return std::count_if( chapter.trace.begin(), chapter.trace.end(), [ & ]( const Record& r ) { return r.tag == tag; } );
	};
	if( count( "sample" ) < 2 ) throw std::runtime_error( "Expected a start and samples" );
	std::cout << "samples=" << count( "sample" ) << " kills=" << count( "kill" ) << " last_ms=" << chapter.trace.back().ms << '\n';
	for( int lifetime : { 5500, 9500 } )
		for( int misses : { 0, 2, -1 } ) SingleReplay( chapter, { misses, lifetime, start, end, false }, seed );
	SingleReplay( chapter, { 0, 5500, 0, 0, true }, seed );
	return 0;
}
catch( const std::exception& error )
{
	std::cerr << error.what() << '\n';
	return 1;
}
