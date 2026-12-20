# Split door recovery

Build with `-DRBDOOM_DOOR_SYNC=ON`. The fork enables it in its Apple Silicon runtime. The default upstream configuration omits it. No assets, settings, save fields or Keep Bodies dependency are required. Disable the flag and rebuild to remove it.

Every 16 simulation frames after events, outside multiplayer and cinematics, look for an automatic two-leaf door with a shared closed origin and opposite resting states. A sleeping leaf may never run Think. Move only the closed leaf through the normal mover and reopen the portal. If the master is already open, schedule its return so both leaves can close. Never invoke Use or unlock a door. See [eligibility checks](repair.inl).

## Regression checks

1. Start Communications with an isolated profile. Verify the locked lobby door stays closed.
2. Load a copy of a compatible save with one open leaf and one closed leaf. With `developer 1`, expect one `Synchronizing split door` line. Check the passage, leave the trigger and wait for both leaves to close.
3. Reverse the two resting states. Exclude locked, no-touch, interlocked, item-gated, moving and larger teams. Check script callbacks and targets on the closed leaf.
4. Build with the flag off to compare. Never modify the original save.

On macOS arm64 the copied Communications save reproduced the split. An instrumented build showed the closed leaf opening and both returning to closed after leaving the trigger. The fresh map stayed locked. The packaged build logged one repair. Both orientations and eleven exclusion cases were checked with test doubles. Disabled hooks passed syntax checks. Windows, Linux, live scripted interlocks and a full disabled build remain untested.
