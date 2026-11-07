"""mss32 (Miles) and binkw32 fakes: run silent, skip movies."""

from api import api


MSS_NAMES = [
    "_AIL_set_sample_playback_rate@8", "_AIL_set_3D_sample_playback_rate@8",
    "_AIL_3D_sample_playback_rate@4", "_AIL_3D_sample_volume@4",
    "_AIL_stream_position@4", "_AIL_set_stream_position@8", "_AIL_serve@0",
    "_AIL_3D_update_position@8", "_AIL_set_3D_sample_loop_count@8",
    "_AIL_set_3D_sample_volume@8", "_AIL_set_3D_sample_effects_level@8",
    "_AIL_start_3D_sample@4", "_AIL_set_3D_room_type@8", "_AIL_WAV_info@8",
    "_AIL_3D_sample_status@4", "_AIL_enumerate_3D_providers@12",
    "_AIL_open_3D_provider@4", "_AIL_3D_provider_attribute@12",
    "_AIL_open_3D_listener@4", "_AIL_set_3D_position@16",
    "_AIL_set_3D_orientation@28", "_AIL_stream_volume@4",
    "_AIL_open_stream@12", "_AIL_set_stream_loop_count@8",
    "_AIL_start_stream@4", "_AIL_stream_status@4", "_AIL_set_stream_volume@8",
    "_AIL_set_sample_loop_count@8", "_AIL_set_sample_pan@8",
    "_AIL_set_sample_volume@8", "_AIL_set_sample_processor@12",
    "_AIL_set_filter_sample_preference@12", "_AIL_set_preference@8",
    "_AIL_get_preference@4", "_AIL_allocate_sample_handle@4",
    "_AIL_mem_free_lock@4", "_AIL_release_sample_handle@4",
    "_AIL_allocate_3D_sample_handle@4", "_AIL_release_3D_sample_handle@4",
    "_AIL_waveOutOpen@16", "_AIL_startup@0", "_AIL_shutdown@0",
    "_AIL_close_3D_provider@4", "_AIL_close_stream@4", "_AIL_end_sample@4",
    "_AIL_end_3D_sample@4", "_AIL_sample_loop_count@4", "_AIL_sample_status@4",
    "_AIL_set_sample_file@12", "_AIL_init_sample@4",
    "_AIL_set_sample_reverb@16", "_AIL_start_sample@4",
    "_AIL_set_3D_sample_file@8", "_AIL_file_read@8",
]


def _init_state(m):
    if getattr(m, "media_ready", False):
        return
    m.media_ready = True
    m.ail_handles = {}
    m.next_ail = 0x00090001
    m.ail_prefs = {}
    m.bink_handles = {}
    m.movie_attempts = []


def _ail(m, a, name):
    if name in ("_AIL_startup@0", "_AIL_serve@0", "_AIL_shutdown@0"):
        return 0
    if name == "_AIL_waveOutOpen@16":
        m.log("  AIL_waveOutOpen -> 0 (no sound device) HYPOTHESIS")
        return 0
    if name == "_AIL_open_3D_provider@4":
        return 0
    if name == "_AIL_allocate_sample_handle@4":
        h = m.next_ail
        m.next_ail += 4
        m.ail_handles[h] = {"kind": "sample"}
        return h
    if name == "_AIL_allocate_3D_sample_handle@4":
        h = m.next_ail
        m.next_ail += 4
        m.ail_handles[h] = {"kind": "3d"}
        return h
    if name == "_AIL_open_stream@12":
        # HYPOTHESIS(no-sound): hand back an inert stream so the front end
        # keeps its music player state machine moving instead of retrying
        # the open every frame.  Nothing is ever mixed.
        h = m.next_ail
        m.next_ail += 4
        m.ail_handles[h] = {"kind": "stream"}
        return h
    if name == "_AIL_file_read@8":
        return 0
    if name == "_AIL_WAV_info@8":
        return 0
    if name == "_AIL_set_preference@8":
        m.ail_prefs[a[0]] = a[1]
        return 1
    if name == "_AIL_get_preference@4":
        return m.ail_prefs.get(a[0], 0)
    if name == "_AIL_set_sample_file@12":
        return 0
    if name == "_AIL_set_3D_sample_file@8":
        return 0
    if name == "_AIL_mem_free_lock@4":
        return 0
    if name == "_AIL_stream_status@4" or name == "_AIL_sample_status@4":
        return 0
    if name == "_AIL_3D_sample_status@4":
        return 0
    if name in ("_AIL_3D_sample_volume@4", "_AIL_stream_volume@4",
                "_AIL_stream_position@4", "_AIL_sample_loop_count@4",
                "_AIL_3D_sample_playback_rate@4"):
        return 0
    return 0


def _mk_mss(name):
    # Miles exports are stdcall-decorated: the @N suffix is the number of
    # *bytes* of arguments, not the argument count.
    nargs = int(name.rsplit("@", 1)[1]) // 4

    def fn(m, a):
        return _ail(m, a, name)
    fn.__name__ = "ail_" + name.strip("_").replace("@", "_")
    api("mss32", name, nargs)(fn)
    return fn


for _n in MSS_NAMES:
    _mk_mss(_n)


# ---------------------------------------------------------------- bink
def _bink(m, a, name):
    if name == "_BinkGetError@0":
        if not getattr(m, "bink_err", 0):
            m.bink_err = m.alloc(64)
            m.write_cstr(m.bink_err, "Bink video unavailable")
        return m.bink_err
    if name == "_BinkOpen@8":
        # HYPOTHESIS(no-movies): report "cannot open" so the front end skips
        # the intro/cutscene and continues to the menu.
        m.log("  BinkOpen('%s') -> 0 (movies skipped) HYPOTHESIS" %
              m.read_cstr(a[0]))
        m.movie_attempts.append(m.read_cstr(a[0]))
        return 0
    if name == "_BinkWait@4":
        return 0
    if name == "_BinkSetSoundSystem@8":
        return 0
    if name == "_BinkOpenMiles@4":
        return 0
    return 0


def _mk_bink(name):
    nargs = int(name.rsplit("@", 1)[1]) // 4

    def fn(m, a):
        return _bink(m, a, name)
    fn.__name__ = "bink_" + name.strip("_").replace("@", "_")
    api("binkw32", name, nargs)(fn)
    return fn


for _n in (
    "_BinkCopyToBuffer@28", "_BinkClose@4", "_BinkDoFrame@4", "_BinkOpen@8",
    "_BinkDDSurfaceType@4", "_BinkNextFrame@4", "_BinkGetError@0",
    "_BinkService@4", "_BinkWait@4", "_BinkPause@8", "_BinkGetSummary@8",
    "_BinkOpenMiles@4", "_BinkSetSoundSystem@8", "_BinkBufferClose@4",
):
    _mk_bink(_n)
