extends SceneTree

func _initialize():
    run.call_deferred()

func click(x, y):
    var point = Vector2(x, y) * Vector2(root.size) / Vector2(1600, 900)
    var motion = InputEventMouseMotion.new()
    motion.position = point
    motion.global_position = point
    root.push_input(motion)
    for down in [true, false]:
        var event = InputEventMouseButton.new()
        event.position = point
        event.global_position = point
        event.button_index = MOUSE_BUTTON_LEFT
        event.pressed = down
        root.push_input(event)
    await create_timer(.28).timeout

func expect(text):
    for label in root.find_children("*", "Label", true, false):
        if label.is_visible_in_tree() and label.text == text:
            return true
    push_error("Missing UI text: " + text)
    quit(1)
    return false

func shot(filename):
    var path = OS.get_environment("CLASS_SCREENSHOTS")
    if path != "":
        await RenderingServer.frame_post_draw
        if root.get_texture().get_image().save_png(path.path_join(filename + ".png")) != OK:
            quit(1)

func run():
    var data = JSON.parse_string(FileAccess.get_file_as_string("res://cards.json"))
    var counts = {}
    for card in data.cards:
        for group in card.get("classIds", []):
            counts[group] = counts.get(group, 0) + 1
    var main = load("res://Main.tscn").instantiate()
    root.add_child(main)
    await create_timer(.65).timeout
    await click(1276, 733)
    if not expect("保存套牌"): return
    for i in data.classes.size():
        var hero = data.classes[i]
        await click(1474, 49)
        if not expect("新建套牌") or not expect(hero.power.name): return
        if i == 0:
            var atlas = root.find_child("Cameos",true,false)
            if not atlas or atlas.find_children("Mask", "MeshInstance3D", true, false).size()!=11:
                push_error("Expected 11 individual portrait models")
                quit(1)
                return
            var texture=atlas.get_texture().get_image()
            for slot in 11:
                var tile=texture.get_region(Rect2i((slot%4)*208,floori(slot/4.)*208,208,208))
                var bounds=tile.get_used_rect()
                if bounds.size.x<140 or bounds.size.y<130 or not Rect2i(2,2,204,204).encloses(bounds):
                    push_error("Blank or clipped portrait "+str(slot)+": "+str(bounds))
                    quit(1)
                    return
            await shot("class-picker")
        var row = floori(i / 4.0)
        var cols = mini(4, data.classes.size() - 4 * row)
        await click(800 - (cols - 1) * 134 + (i % 4) * 268, 272 + row * 187)
        if not expect(hero.name + "   ·   " + hero.hero) or not expect("待调整     0 / 30"): return
        var total = counts[hero.id] + counts[0.0]
        if not expect("%d 种" % total): return
        await click(307, 125)
        if not expect("%d 种" % counts[hero.id]): return
        await click(124, 287)
        if not expect("待调整     1 / 30"): return
        await click(1004, 830)
        if not expect("%d 种" % total): return
        var world=root.find_child("BinderyView",true,false)
        var art={}
        for glass in world.find_children("Glass","MeshInstance3D",true,false):
            var texture=glass.material_override.get_shader_parameter("art")
            if texture: art[texture.get_rid()]=true
        if art.size() < 8 or not world.find_child("ClassSeal%d"%int(hero.id),true,false):
            push_error("Missing distinct portraits for " + hero.name)
            quit(1)
            return
        print("PASS ", hero.name, " ", hero.power.name)
    await shot("death-knight-builder")
    quit(0)
