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

func pointer(at, kind, held=false):
    var e = InputEventMouseMotion.new() if kind == "move" else InputEventMouseButton.new()
    e.position = at * Vector2(root.size) / Vector2(1600,900)
    e.global_position = e.position
    if kind != "move":
        e.button_index = MOUSE_BUTTON_RIGHT if kind == "right" else MOUSE_BUTTON_LEFT
        e.pressed = held
    e.button_mask = MOUSE_BUTTON_MASK_LEFT if held else 0
    root.push_input(e)

func drag(start, end):
    pointer(start, "move")
    pointer(start, "left", true)
    for i in 16:
        pointer(start.lerp(end, (i+1)/16.), "move", true)
        await create_timer(.018).timeout

func impact():
    var aim = Vector2(800,131)
    await drag(Vector2(1114,494), aim)
    pointer(aim, "left")
    pointer(Vector2(287,664), "move")
    for i in 150:
        var delta = root.find_child("ArmorDelta",true,false)
        if delta != null and delta.modulate.a > .8:
            await create_timer(.092).timeout
            var damage = root.find_child("StatDelta",true,false)
            if damage == null or delta.text != "−2" or damage.text != "−4": return fail("Net damage mismatch")
            var hp = root.find_children("Hp", "Label", true, false).filter(func(n): return n.global_position.y < 200 and n.is_visible_in_tree())
            if hp.size() != 1 or hp[0].text != "15": return fail("Hero health incorrect on impact")
            await screenshot("fracture")
            await create_timer(.7).timeout
            if root.find_child("ArmorImpact",true,false) != null: return fail("Impact leaked")
            print("PASS impact, gross=6 armor=2 net=4")
            quit(0)
            return
        await process_frame
    fail("Did not observe armor impact")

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
    if OS.get_environment("BATTLE_TEST") == "impact": return await impact()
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
