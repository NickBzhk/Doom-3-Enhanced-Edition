// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside namespace director after retry.h and Log.
static constexpr char retryFile[] = "director-retry.bin";
static constexpr char retryPending[] = "director-retry.bin.tmp";
static constexpr int retryFormat = 1;
static constexpr int retryFileBytes = 4 + retry::Capacity * 7 * 4;

static retry::Memory retryMemory;
static retry::Attempt retryAttempt;
static retry::Key retryKey;
static idStr retryProfile;

static std::uint32_t RetryWallTime()
{
	const time_t now = time( nullptr );
	return now > 0 && static_cast<std::uint64_t>( now ) <= UINT32_MAX ? static_cast<std::uint32_t>( now ) : 0;
}

static retry::Point RetryPoint( const idVec3& origin )
{
	return { origin.x, origin.y, origin.z };
}

static retry::Memory ReadRetryMemory( const idStr& path )
{
	retry::Memory memory;
	idFile* file = fileSystem->OpenExplicitFileRead( path );
	if( !file ) return memory;

	int version = 0;
	int bytes = 0;
	if( file->Length() == retryFileBytes && file->ReadInt( version ) == 4 && version == retryFormat )
	{
		bytes = 4;
		for( retry::Entry& entry : memory.entries )
		{
			bytes += file->ReadInt( entry.key.run );
			bytes += file->ReadUnsignedInt( entry.key.map );
			bytes += file->ReadFloat( entry.position.x );
			bytes += file->ReadFloat( entry.position.y );
			bytes += file->ReadFloat( entry.position.z );
			bytes += file->ReadInt( entry.deaths );
			bytes += file->ReadUnsignedInt( entry.lastDeath );
		}
	}
	fileSystem->CloseFile( file );
	return bytes == retryFileBytes ? memory : retry::Memory{};
}

static bool SaveRetryMemory()
{
	idFile* file = fileSystem->OpenFileWrite( retryPending, "fs_savepath" );
	if( !file ) return false;

	int bytes = file->WriteInt( retryFormat );
	for( const retry::Entry& entry : retryMemory.entries )
	{
		bytes += file->WriteInt( entry.key.run );
		bytes += file->WriteUnsignedInt( entry.key.map );
		bytes += file->WriteFloat( entry.position.x );
		bytes += file->WriteFloat( entry.position.y );
		bytes += file->WriteFloat( entry.position.z );
		bytes += file->WriteInt( entry.deaths );
		bytes += file->WriteUnsignedInt( entry.lastDeath );
	}
	fileSystem->CloseFile( file );
	const idStr pendingPath = fileSystem->RelativePathToOSPath( retryPending, "fs_savepath" );
	if( bytes == retryFileBytes )
	{
		file = fileSystem->OpenExplicitFileRead( pendingPath );
		const bool complete = file && file->Length() == retryFileBytes;
		if( file ) fileSystem->CloseFile( file );
		if( complete && fileSystem->RenameFile( retryPending, retryFile, "fs_savepath" ) ) return true;
	}
	remove( pendingPath );
	return false;
}

static void ResetRetryAttempt( const idPlayer* restoredPlayer = nullptr )
{
	retryAttempt = {};
	retryKey = {};
	if( restoredPlayer ) retryAttempt.ObserveLife( restoredPlayer->health > 0 );
}

static bool BeginRetryAttempt( const idDict& state )
{
	if( state.GetInt( "dir_mode" ) != 2 || !Running() ) return false;
	const int run = state.GetInt( "dir_run" );
	if( run <= 0 ) return false;
	if( retryKey.run != run )
	{
		const char* map = gameLocal.GetMapName();
		if( retryKey.run ) retryAttempt = {};
		retryKey = { run, CRC32_BlockChecksum( map, idStr::Length( map ) ) };
		const idStr path = fileSystem->RelativePathToOSPath( retryFile, "fs_savepath" );
		if( path != retryProfile )
		{
			retryProfile = path;
			retryMemory = ReadRetryMemory( path );
		}
	}
	return true;
}

static void UpdateRetryAttempt( idPlayer* player, const idDict& state, const idVec3& origin )
{
	if( !player || !BeginRetryAttempt( state ) || !retryAttempt.ObserveLife( player->health > 0 ) ) return;
	const int count = retryMemory.RecordDeath( retryKey, RetryPoint( origin ), RetryWallTime() );
	if( count )
	{
		Log( "retry death run=%d map=%s count=%d persisted=%d", retryKey.run, gameLocal.GetMapName(), count,
			SaveRetryMemory() );
	}
}

static void UpdateRetryProgress( const idDict& state, const idVec3& origin, bool quiet )
{
	if( !BeginRetryAttempt( state ) ) return;
	const int remaining = retryAttempt.Advance( retryMemory, retryKey, RetryPoint( origin ), RetryWallTime(), gameLocal.time, quiet );
	if( remaining >= 0 )
	{
		Log( "retry progress run=%d map=%s remaining=%d persisted=%d", retryKey.run, gameLocal.GetMapName(), remaining,
			SaveRetryMemory() );
	}
}

static bool RetryRelief( const idDict& state, const idVec3& origin )
{
	return BeginRetryAttempt( state ) && retryMemory.Relief( retryKey, RetryPoint( origin ), RetryWallTime() );
}
