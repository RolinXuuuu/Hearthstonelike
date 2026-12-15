extends SceneTree

func _initialize():
    run.call_deferred()

func screenshot(name):
    await RenderingServer.frame_post_draw
    var path = OS.get_environment("BATTLE_SHOTS").path_join(name + ".png")
    if root.get_texture().get_image().save_png(path) != OK:
        push_error(path)
        quit(1)

func fail(message):
    push_error(message)
    quit(1)

func run():
    root.add_child(load("res://Main.tscn").instantiate())
    for i in 120:
        if root.find_child("MeridianView",true,false) != null: break
        await create_timer(.05).timeout
    await create_timer(.65).timeout
    var stage = root.find_child("MeridianView",true,false)
    if stage == null or stage.find_children("Piece*", "Node3D", true, false).size() != 14:
        return fail("Expected 14 units on the board")
    if stage.find_children("Mask", "MeshInstance3D", true, false).size() != 2:
        return fail("Expected two class models")
    var text = root.find_children("*", "Label", true, false).map(func(label): return label.text)
    if text.count("流放") != 2 or not text.has("残骸  7"):
        return fail("Edge cards or class resource mismatch")
    var armor = root.find_children("Armor", "Label", true, false).map(func(label): return label.text)
    if not armor.has("2") or not armor.has("8"): return fail("Armor did not reach both heroes")
    await screenshot("full-board")
    print("display=",root.size," vsync=",DisplayServer.window_get_vsync_mode()," refresh=",DisplayServer.screen_get_refresh_rate()," cap=",Engine.max_fps,
        " draws=",Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME),
        " primitives=",Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME))
    var spans = []
    for i in 180:
        var start = Time.get_ticks_usec()
        await RenderingServer.frame_post_draw
        spans.append((Time.get_ticks_usec() - start) * .001)
    spans.sort()
    print("PASS full board, frames=",spans.size()," fps=",1000./spans.reduce(func(a,b): return a+b)*spans.size()," p95_ms=",spans[170])
    quit(0)
