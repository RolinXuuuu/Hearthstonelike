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

func purchase(x, y, total):
    # The shop tab stays fixed even when the purchase changes the card grid.
    var sample = Vector2i(window_point(Vector2(434,51)))
    var before = root.get_texture().get_image().get_pixelv(sample).get_luminance()
    var check = func():
        var current = root.get_texture().get_image().get_pixelv(sample).get_luminance()
        if absf(current - before) > .03:
            push_error("Shop flashed during purchase: %f -> %f" % [before, current])
            quit(1)
    RenderingServer.frame_post_draw.connect(check)
    await click(x,y)
    await expect("已收集   %d / 120 张" % total)
    RenderingServer.frame_post_draw.disconnect(check)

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

func playing_models():
    return root.find_children("*", "AnimationPlayer", true, false).filter(func(p): return p.is_playing()).size()

func display_settings(main):
    await click(1531,61)
    await expect("流畅")
    await wait_frame(.18)
    await click(709,459)
    await wait_frame(.19)
    await click(661,536)
    await click(856,536)
    await shot("display-settings")
    await click(952,632)
    main.queue_free()
    await wait_frame()
    root.add_child(load("res://Main.tscn").instantiate())
    await wait_frame(.36)
    await click(1531,61)
    await expect("流畅")
    await wait_frame(.2)
    var toggles = root.find_children("*", "CheckBox", true, false)
    var views = root.find_children("*", "SubViewport", true, false)
    if toggles.size() != 2 or not toggles.all(func(box): return box.button_pressed) or not views.any(func(v): return v.size == Vector2i(1280,720)):
        push_error("Graphics preferences were lost after recreating the client")
        quit(1)
        return
    print("UI OK: display preferences restored")
    quit(0)

func run():
    var main = load("res://Main.tscn").instantiate()
    root.add_child(main)
    await wait_frame(.4)
    await expect("挑战陪练")
    if OS.has_environment("EMBER_PLAYER_TEST"):
        await account_flow()
        return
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
    var board_models = playing_models()
    move(Vector2(800,490))
    await wait_frame(.4)
    if board_models != 4 or playing_models() != board_models + 1:
        push_error("Expected four playing board rigs plus one live hover portrait")
        quit(1)
        return
    await shot("unit-preview")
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
    await wait_frame(.65)
    await click(649,694)
    await expect("挑战陪练")
    await display_settings(main)

func fill(placeholder, value):
    for field in root.find_children("*", "LineEdit", true, false):
        if field.is_visible_in_tree() and field.placeholder_text.begins_with(placeholder):
            field.text = value
            field.text_changed.emit(value)
            return
    push_error("Missing field: " + placeholder)
    quit(1)

func account_flow():
    await click(140,62)
    await wait_frame(.2)
    await expect("账号登录")
    await click(800,623)
    await wait_frame(.2)
    await expect("创建账号")
    fill("账号", "星海旅人")
    fill("密码", "test-player-pass")
    fill("再次输入", "test-player-pass")
    await shot("player-register")
    await click(800,595)
    await expect("星海旅人")
    await wait_frame(.35)
    await shot("player-home")
    await click(560,62)
    await expect("已收集   56 / 120 张")
    await click(634,124)
    await wait_frame(.25)
    await shot("player-shop")
    await purchase(164,454,57)
    await purchase(164,454,58)
    await purchase(1426,50,120)
    await expect("已集齐全部卡牌")
    await click(214,54)
    await expect("前往商城")
    await wait_frame(.25)
    await shot("player-collection")
    await click(66,48)
    await click(1148,749)
    await expect("我的收藏")
    await click(1545,50)
    fill("套牌名称", "远洋之歌")
    await wait_frame(.25)
    await shot("player-builder")
    await click(1290,829)
    await expect("远洋之歌")
    await click(1142,539)
    await expect("全部保留")
    await click(797,772)
    await expect("结束回合")
    await wait_frame(.35)
    await click(1553,48)
    await expect("确认认输？")
    await wait_frame(.15)
    await click(912,482)
    await expect("落败")
    await wait_frame(.65)
    await click(649,694)
    await expect("远洋之歌")
    await click(721,65)
    await expect("落败")
    await expect("远洋之歌")
    await wait_frame(.3)
    await shot("player-history")
    await click(63,54)
    await click(148,56)
    await expect("退出账号")
    await wait_frame(.2)
    await click(919,535)
    await expect("登录 / 注册")
    await expect("逐日之火")
    await click(140,62)
    await wait_frame(.2)
    fill("账号", "星海旅人")
    fill("密码", "test-player-pass")
    await click(806,564)
    await expect("星海旅人")
    await click(1418,399)
    await click(1418,399)
    await expect("远洋之歌")
    quit(0)
