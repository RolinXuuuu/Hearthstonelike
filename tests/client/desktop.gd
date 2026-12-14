extends SceneTree

# Send viewport input through the same Control and _Input paths as the desktop player.
func _initialize():
    run.call_deferred()

func wait_frame(seconds = .09):
    await create_timer(seconds).timeout

func window_point(point: Vector2):
    return point * Vector2(root.size) / Vector2(1600,900)

func move(point: Vector2, held = false):
    var event = InputEventMouseMotion.new()
    event.position = window_point(point)
    event.global_position = event.position
    event.button_mask = MOUSE_BUTTON_MASK_LEFT if held else 0
    root.push_input(event)

func button(point: Vector2, down: bool):
    var event = InputEventMouseButton.new()
    event.position = window_point(point)
    event.global_position = event.position
    event.button_index = MOUSE_BUTTON_LEFT
    event.pressed = down
    event.button_mask = MOUSE_BUTTON_MASK_LEFT if down else 0
    root.push_input(event)

func click(x, y):
    var p = Vector2(x,y)
    move(p)
    button(p,true)
    button(p,false)
    await wait_frame(.15)

func find_text(text):
    for label in root.find_children("*", "Label", true, false):
        if label.is_visible_in_tree() and label.text == text:
            return true
    return false

func expect(text):
    for i in 30:
        if find_text(text):
            print("UI OK: ", text)
            return
        await wait_frame()
    push_error("UI missing: " + text)
    quit(1)

func shot(name):
    if OS.has_environment("EMBER_SCREENSHOTS"):
        await RenderingServer.frame_post_draw
        root.get_texture().get_image().save_png(OS.get_environment("EMBER_SCREENSHOTS") + "/" + name + ".png")

func run():
    root.add_child(load("res://Main.tscn").instantiate())
    await wait_frame(.4)
    await expect("挑战陪练")
    await click(1160,648)
    await expect("创建房间")
    await wait_frame(.15)
    await click(1059,307)
    await click(1150,748)
    await expect("保存套牌")
    await click(1480,295)
    await expect("待调整     29 / 30")
    await click(319,310)
    await expect("可用     30 / 30")
    await click(681,826)
    await expect("2  /  5")
    await click(64,55)
    await click(1130,539)
    await expect("全部保留")
    await wait_frame(.55)
    await click(335,442)
    await click(956,442)
    await expect("替换 2 张")
    await shot("mulligan")
    await click(809,774)
    await expect("第 8 回合")
    await wait_frame(.2)
    await shot("nine-cards")
    # Neither a card dropped over the log nor a spell aimed at an ally may submit.
    for from_x in [535,458]:
        var start = Vector2(from_x,814)
        var end = Vector2(57,400) if from_x == 535 else Vector2(795,490)
        move(start)
        button(start,true)
        move(end,true)
        button(end,false)
        await wait_frame()
    move(Vector2(458,814))
    await wait_frame(.2)
    await shot("hover")
    button(Vector2(458,814),true)
    move(Vector2(810,126),true)
    await wait_frame()
    await shot("aim")
    button(Vector2(810,126),false)
    await expect("选择一张牌")
    await wait_frame(.55)
    await shot("discover")
    await click(800,426)
    await expect("选择一项效果")
    await click(1035,450)
    await expect("天光信标 · 选择目标")
    await click(800,500)
    await wait_frame(.3)
    await click(800,500)
    await click(800,300)
    await wait_frame(.6)
    await click(1467,398)
    await expect("胜利")
    await click(800,620)
    await expect("挑战陪练")
    quit(0)
