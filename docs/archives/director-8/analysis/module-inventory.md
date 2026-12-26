# Change boundaries

| Concern | Owner in [the module](../../../../modules/director/README.md) | Contract |
| --- | --- | --- |
| World identity | campaign.h, campaign.inl, director.inl, retry.inl | One active version check and a single-use import |
| Decisions | schedule.h, pacing.h, roster.inl | Local wave count and conditional pair preference |
| Geometry | approach.h, approach.inl, placement.inl, doors.h, lockdown.inl | Check live hull, sight, path and escape bounds |
| Transfer | play.py and Delta HD shortcut | Lock and copy a compatible checkpoint |
| Comparison | replay.cpp | Reuse retained observations without predicting map geometry |
