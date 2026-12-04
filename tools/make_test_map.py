"""Creates /Game/Maps/TestMap: floor, jump blocks, lights, PlayerStart. Run with UnrealEditor-Cmd -ExecutePythonScript."""
import unreal

MAP = '/Game/Maps/TestMap'
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

unreal.EditorAssetLibrary.make_directory('/Game/Maps')
les.new_level(MAP)

cube = unreal.EditorAssetLibrary.load_asset('/Engine/BasicShapes/Cube')


def block(name, loc, scale):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc)
    a.set_actor_label(name)
    a.static_mesh_component.set_static_mesh(cube)
    a.set_actor_scale3d(scale)
    return a


# 10000 x 10000 floor, top surface at z = 0
block('Floor', unreal.Vector(0, 0, -50), unreal.Vector(100, 100, 1))
# Jump / step blocks
block('Step_Low', unreal.Vector(600, 0, 25), unreal.Vector(3, 3, 0.5))
block('Step_Mid', unreal.Vector(900, 0, 50), unreal.Vector(3, 3, 1.0))
block('Step_High', unreal.Vector(1200, 0, 100), unreal.Vector(3, 3, 2.0))
block('Wall', unreal.Vector(0, 1500, 150), unreal.Vector(20, 1, 3))

eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 100)).set_actor_label('PlayerStart')

sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(0, -45, -30))
sun.set_actor_label('Sun')
eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label('SkyAtmosphere')
eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 500)).set_actor_label('SkyLight')

ok = les.save_current_level()
unreal.log('TESTMAP_SAVED=%s' % ok)
unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
