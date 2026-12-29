# SPDX-License-Identifier: CC0-1.0
"""Class loaders, group A: the player, agents and bosses, vehicles, switches, collectibles, lasers.

Each of these retail loaders reads the stream only through its parent's loader (LoadCollider, or
LoadAgent / LoadCollectible, which call it). What they do after it, ResolveObjectLinks,
FindOrGroupTriggeredEffects, LoadTrigger, ResolveAgentClip(s), FindFirstObjectById and
StartAndDetachObject, resolves links among objects already read and takes no stream.
"""

from . import common
from .registry import loader


@loader("LoadPlayer")
def load_player(s, obj, ctx):
    """LoadPlayer (src/game/player/player.cpp)."""
    common.load_collider(s, obj, ctx)


@loader("LoadAgent")
def load_agent(s, obj, ctx):
    """LoadAgent (src/game/enemies/agent.cpp)."""
    common.load_collider(s, obj, ctx)


@loader("LoadMuggshotBoss")
def load_muggshot_boss(s, obj, ctx):
    """LoadMuggshotBoss (src/game/enemies/muggshot_boss.cpp)."""
    load_agent(s, obj, ctx)


@loader("LoadMzRubyBoss")
def load_mz_ruby_boss(s, obj, ctx):
    """LoadMzRubyBoss (src/game/enemies/mz_ruby_boss.cpp)."""
    load_agent(s, obj, ctx)


@loader("LoadMzRubyDodgeCollider")
def load_mz_ruby_dodge_collider(s, obj, ctx):
    """LoadMzRubyDodgeCollider (src/game/enemies/mz_ruby_boss.cpp)."""
    common.load_collider(s, obj, ctx)


@loader("LoadSubmarine")
def load_submarine(s, obj, ctx):
    """LoadSubmarine (src/game/minigames/submarine.cpp)."""
    common.load_collider(s, obj, ctx)


@loader("LoadSwampSkiff")
def load_swamp_skiff(s, obj, ctx):
    """LoadSwampSkiff (src/game/minigames/swamp_skiff.cpp)."""
    common.load_collider(s, obj, ctx)


@loader("LoadBreakable")
def load_masked_collider(s, obj, ctx):
    """LoadBreakable (src/game/objects/breakable.cpp); the receiver lookup reads nothing."""
    common.load_collider(s, obj, ctx)


@loader("LoadSwitch")
def load_switch(s, obj, ctx):
    """LoadSwitch (src/game/objects/switch.cpp)."""
    common.load_collider(s, obj, ctx)


@loader("LoadTriggerVolume")
def load_trigger_volume(s, obj, ctx):
    """LoadTriggerVolume (src/game/objects/switch.cpp)."""
    common.load_collider(s, obj, ctx)


@loader("LoadCollectible")
def load_collectible(s, obj, ctx):
    """LoadCollectible (src/game/objects/collectible.cpp)."""
    common.load_collider(s, obj, ctx)


@loader("LoadClueBottle")
def load_clue_bottle(s, obj, ctx):
    """LoadClueBottle (src/game/objects/collectible.cpp); the keyframe lookup reads nothing."""
    load_collectible(s, obj, ctx)


@loader("LoadLaser")
def load_laser(s, obj, ctx):
    """LoadLaser (src/game/objects/security_device.cpp)."""
    common.load_collider(s, obj, ctx)
