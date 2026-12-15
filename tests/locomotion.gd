extends SceneTree
# Real importer and sub-frame motion checks; the rig and tracks are never patched.
var failed = []
func check(ok,why):
    if not ok:
        failed.append(why)
        printerr("FAIL: ",why)
func _initialize():
    await process_frame
    var path=OS.get_environment('MOTION')
    if path=='':path='res://Locomotion.glb'
    var model=load(path).instantiate()
    root.add_child(model)
    var sk:Skeleton3D
    for node in model.find_children('*','Skeleton3D',true,false):sk=node
    var players=model.find_children('*','AnimationPlayer',true,false)
    if players.is_empty() or not sk is Skeleton3D:
        printerr('Missing animation player or skeleton')
        quit(1);return
    var p=players[0]
    p.callback_mode_process=AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
    print('Godot: ',path,' bones=',sk.get_bone_count(),' clips=',p.get_animation_list())
    for data in [['Walk',1.42,1.067,.093,.431],['Jog',2.11,.74,.053,.202],['Sprint',3.22,.633,.032,.171]]:
        var clip=data[0]
        check(p.has_animation(clip),'missing '+clip)
        if not p.has_animation(clip):continue
        var anim=p.get_animation(clip)
        check(absf(anim.length-data[2])<.001,'duration '+clip)
        p.play(clip);p.advance(0.)
        for side in ['Left','Right']:
            var ankle_id=sk.find_bone(side+'Foot');var toe_id=sk.find_bone(side+'Toe')
            var palm_id=sk.find_bone(side+'Hand');var hip_id=sk.find_bone('Hips')
            var hand=[];var rise=[];var angles=[];var low=1.;var planted=[];var drift=0.;var ground=0.
            for k in 385:
                var phase=k/384.
                var u=fposmod(phase+(0.5 if side=='Right' else 0.),1.)
                p.seek(u*anim.length,true);p.advance(0.)
                var foot=sk.get_bone_global_pose(ankle_id)
                var hip=sk.get_bone_global_pose(hip_id).origin
                var palm=sk.get_bone_global_pose(palm_id).origin-hip
                hand.append(palm.z);rise.append(foot.origin.y);angles.append(rad_to_deg(foot.basis.get_euler().x))
                var toe=sk.get_bone_global_pose(toe_id)*Vector3(.009,-.032,.057) if toe_id>=0 else foot*Vector3(0,-.102,.116)
                var heel=foot*Vector3(0,-.102,-.046)
                low=minf(low,minf(heel.y,toe.y))
                if phase>=data[3] and phase<=data[4]:
                    var plant=foot.origin+Vector3.BACK*data[1]*phase
                    if not planted.is_empty():
                        drift=maxf(drift,plant.distance_to(planted[0]))
                    planted.append(plant);ground=maxf(ground,absf(minf(heel.y,toe.y)))
            var amp=hand.max()-hand.min();var height=rise.max()-rise.min();var roll=angles.max()-angles.min()
            print(clip,' ',side,'  swing=',snappedf(amp,.001),'m lift=',snappedf(height,.001),'m roll=',snappedf(roll,.1),'° planted=',planted.size(),' drift=',snappedf(1000*drift,.01),'mm low=',snappedf(low*1000,.01),'mm gap=',snappedf(ground*1000,.01),'mm')
            check(planted.size()>30 and drift<.012 and low>-.013 and ground<.012,clip+side+' foot contact')
            check(roll>(44. if clip=='Walk' else 60.) and height>(.48 if clip=='Sprint' else .12),clip+side+' ankle motion')
            check(amp>(.39 if clip=='Walk' else .46),clip+side+' swing')
    model.queue_free();await process_frame;await process_frame
    print('LOCOMOTION: ',failed)
    quit(int(not failed.is_empty()))
