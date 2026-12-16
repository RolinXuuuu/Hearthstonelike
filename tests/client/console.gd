extends SceneTree

func _initialize():
    run.call_deferred()

func point(x, y):
    return Vector2(x, y) * Vector2(root.size) / Vector2(1600, 900)

func move(x, y):
    var motion = InputEventMouseMotion.new()
    motion.position = point(x, y)
    motion.global_position = motion.position
    root.push_input(motion)

func mouse(x, y, down, key = MOUSE_BUTTON_LEFT):
    var e = InputEventMouseButton.new()
    e.position = point(x, y)
    e.global_position = e.position
    e.button_index = key
    e.pressed = down
    e.button_mask = MOUSE_BUTTON_MASK_LEFT if down and key == MOUSE_BUTTON_LEFT else 0
    root.push_input(e)

func click(x, y):
    move(x, y)
    print("Click ", x, ",", y, " ", root.gui_get_hovered_control())
    mouse(x, y, true)
    mouse(x, y, false)
    await create_timer(.22).timeout

func expect(text):
    for label in root.find_children("*", "Label", true, false):
        if label.is_visible_in_tree() and label.text == text: return true
    push_error("Missing: " + text)
    quit(1)
    return false

func shot(name):
    var folder = OS.get_environment("CONSOLE_SHOTS")
    if folder.is_empty(): return
    await RenderingServer.frame_post_draw
    if root.get_texture().get_image().save_png(folder.path_join(name + ".png")) != OK: quit(1)

func check_paper(view, cards):
    var leaves = view.find_children("Leaf*", "Node3D", true, false)
    if leaves.size() != 3 or view.find_children("Typeset", "SubViewport", true, false).size() != 3: return false
    for leaf in leaves:
        var id = int(str(leaf.name).trim_prefix("Leaf"))
        var frame = leaf.get_node_or_null("Print" + str(id))
        if not frame or not frame.find_child("Setting", true, false): return false
        var window = frame.get_node("Glass")
        var text = frame.get_node("Inscriptions")
        if window.position.z >= text.position.z or not window.material_override.get_shader_parameter("art"): return false
        var paper = leaf.get_node("Typeset")
        var labels = paper.find_children("*", "Label", true, false).map(func(n): return n.text)
        if not labels.has(cards[id].name) or not labels.has(str(int(cards[id].cost))): return false
        var bounds = paper.get_texture().get_image().get_used_rect()
        if bounds.size.y < 605 or bounds.size.x < 310: return false
    return true

func esc():
    for down in [true, false]:
        var key = InputEventKey.new()
        key.keycode = KEY_ESCAPE
        key.pressed = down
        root.push_input(key)
    await create_timer(.27).timeout

func check_display():
    for box in root.find_children("*", "CheckBox", true, false):
        if not box.is_visible_in_tree() or box.text != "垂直同步": continue
        var center = box.get_global_rect().get_center()
        for enabled in [true, false]:
            if box.button_pressed == enabled: return false
            await click(center.x, center.y)
            var config = ConfigFile.new()
            if config.load("user://display.cfg") != OK: return false
            if config.get_value("display", "vsync") != enabled or box.button_pressed != enabled: return false
            if (DisplayServer.window_get_vsync_mode() != DisplayServer.VSYNC_DISABLED) != enabled: return false
        print("PASS vsync switch and persistence")
        return true
    return false

func check_audio():
    for tip in ["静音", "开启音效"]:
        var keys=root.find_children("*","Button",true,false).filter(func(b): return b.is_visible_in_tree() and b.tooltip_text==tip)
        if keys.size()!=1: return false
        var p=keys[0].get_global_rect().get_center()
        await click(p.x,p.y)
        var active=root.find_children("*","AudioStreamPlayer",true,false).filter(func(c): return c.stream!=null)
        if (tip=="静音")!=active.is_empty(): return false
    print("PASS mute stops channels and unmute restores playback")
    return true

func run():
    var data = JSON.parse_string(FileAccess.get_file_as_string("res://cards.json"))
    var cards = {}
    for card in data.cards: cards[int(card.id)] = card
    root.add_child(load("res://Main.tscn").instantiate())
    await create_timer(.86).timeout
    await shot("home")
    var view = root.find_child("ConsoleView", true, false)
    var dial = view.find_child("Ratchet", true, false)
    var first = dial.rotation.z
    for i in data.classes.size():
        var hero = data.classes[i]
        if not check_paper(view, cards):
            push_error("Missing printed frame for " + hero.name)
            quit(1)
            return
        if not expect(hero.hero + "   ·   " + hero.name) or not expect(hero.preset): return
        if not expect(hero.power.name + "    %d 费" % hero.power.cost): return
        if view.find_children("Mask", "MeshInstance3D", true, false).size() != 1 or view.find_children("Leaf*", "Node3D", true, false).size() != 3:
            push_error("Stale or missing meshes for " + hero.name)
            quit(1)
            return
        print("PASS ", hero.name, " ", hero.preset)
        if i == 1 or i == 10:
            await create_timer(.6).timeout
            await shot("home-" + str(i+1))
        await click(786,448)
    if absf(dial.rotation.z - first) < .1:
        push_error("Ratchet did not advance")
        quit(1)
        return
    await click(112,448)
    if not expect(data.classes.back().preset): return
    move(522,410)
    mouse(522,410,true)
    move(306,417)
    mouse(306,417,false)
    await create_timer(.34).timeout
    if not expect(data.classes.front().preset): return
    mouse(450,430,true,MOUSE_BUTTON_WHEEL_DOWN)
    mouse(450,430,false,MOUSE_BUTTON_WHEEL_DOWN)
    await create_timer(.25).timeout
    if not expect(data.classes[1].preset): return
    mouse(450,430,true,MOUSE_BUTTON_WHEEL_UP)
    mouse(450,430,false,MOUSE_BUTTON_WHEEL_UP)
    await create_timer(.5).timeout
    if not expect(data.classes.front().preset): return
    var leaf = view.find_children("Leaf*", "Node3D", true, false).back()
    var z = leaf.position.z
    move(1148,285)
    await create_timer(.3).timeout
    if leaf.position.z <= z+.4:
        push_error("Card did not lift")
        quit(1)
        return
    await shot("lift")
    var face=leaf.find_child("Print*",true,false)
    move(1078,231)
    await create_timer(.19).timeout
    var yaw=face.rotation.y
    move(1216,335)
    await create_timer(.19).timeout
    if yaw-face.rotation.y<.28: return fail_card("Missing relief motion")
    await shot("lean")
    move(841,382)
    await create_timer(.29).timeout
    if absf(leaf.position.z-z)>.01 or face.rotation.length()>.01: return fail_card("Display did not settle")
    print("PASS relief, 33 prints, responsive depth, lift and return")
    for entry in [[1148,285,"保存套牌"],[1020,733,"创建房间"],[157,56,"账号登录"],[1144,55,"账号登录"],
            [1284,55,"账号登录"],[1424,55,"账号登录"],[1542,55,"设置"],[1276,733,"保存套牌"]]:
        await click(entry[0],entry[1])
        if not expect(entry[2]): return
        if entry[2] == "设置" and not await check_display():
            push_error("Failed to switch vsync or persist the display setting")
            quit(1)
            return
        if entry[2] == "设置" and not await check_audio():
            push_error("Could not stop or restart sound channels")
            quit(1)
            return
        if entry[2] == "保存套牌" and not expect("战士   ·   铸锋"): return
        await esc()
        if not expect("挑战陪练"): return
    if OS.has_environment("TEST_BATTLE"):
        await click(1148,600)
        await create_timer(1.5).timeout
        if not expect("起手换牌"): return
        await shot("mulligan")
    print("PASS console")
    quit(0)

func fail_card(message):
    push_error(message)
    quit(1)
