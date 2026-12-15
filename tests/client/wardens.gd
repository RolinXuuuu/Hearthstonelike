extends SceneTree

func _initialize():
    run.call_deferred()

func fail(message):
    push_error(message)
    quit(1)

func run():
    root.add_child(load("res://Main.tscn").instantiate())
    var sheet = Image.create_empty(5*232,11*232,false,Image.FORMAT_RGB8)
    var names = ["Spawn","Idle","Attack","Cast","Hit"]
    var poses = {}
    for id in range(1,12):
        await create_timer(.73).timeout
        var view = root.find_child("ConsoleView",true,false)
        var motion = view.find_child("WardenMotion",true,false)
        if not motion or not motion.has_method("Play"): return fail("Motion rig missing: "+str(id))
        var model = motion.get_parent()
        var mask = model.find_child("Mask",true,false)
        var crest = model.find_child("Crest",true,false)
        var chest = model.find_child("Raiment",true,false)
        var eyes = model.find_child("Gaze",true,false)
        # Sample the actual player rig at fixed local times, independent of screenshot I/O.
        motion.set_process(false)
        for i in names.size():
            motion.call("Rest")
            var base = mask.rotation_degrees
            var armor = chest.rotation_degrees
            var crown = crest.rotation_degrees
            motion.call("Play", names[i], 1.)
            motion.call("_Process",[.19,.47,.22,.17,.076][i])
            if mask.rotation_degrees.distance_to(base)<.1 or chest.rotation_degrees==armor or crest.rotation_degrees==crown:
                return fail("Stuck joint: %d %s" % [id,names[i]])
            if (eyes.scale.y < .55) != (i in [0,4]): return fail("Eye hinge: %d %s" % [id,names[i]])
            if i==3:
                var pose = Vector3i((mask.rotation_degrees-base).round())
                if poses.has(pose): return fail("Repeated casting pose: "+str(pose))
                poses[pose] = true
            await RenderingServer.frame_post_draw
            var sample = view.get_texture().get_image().get_region(Rect2i(260,245,556,556))
            sample.convert(Image.FORMAT_RGB8)
            sample.resize(232,232,Image.INTERPOLATE_LANCZOS)
            sheet.blit_rect(sample,Rect2i(0,0,232,232),Vector2i(i*232,(id-1)*232))
        print("PASS motion hero=",id," joints=4 poses=",names)
        root.find_children("Next","Button",true,false)[0].pressed.emit()
    if sheet.save_png(OS.get_environment("WARDEN_SHEET"))!=OK: return fail("Could not write the motion sheet")
    root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
