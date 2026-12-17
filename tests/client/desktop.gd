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
    event.position = point
    event.global_position = event.position
    event.button_mask = MOUSE_BUTTON_MASK_LEFT if held else 0
    root.push_input(event,true)

func button(point: Vector2, down: bool):
    var event = InputEventMouseButton.new()
    event.position = point
    event.global_position = event.position
    event.button_index = MOUSE_BUTTON_LEFT
    event.pressed = down
    event.button_mask = MOUSE_BUTTON_MASK_LEFT if down else 0
    root.push_input(event,true)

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
    var all = root.find_children("*","Label",true,false).filter(func(n):return n.is_visible_in_tree()).map(func(n):return n.text)
    push_error("UI missing: " + text + " in " + str(all).left(480))
    quit(1)

func shot(name):
    if DisplayServer.get_name()!="headless" and OS.has_environment("EMBER_SCREENSHOTS"):
        await RenderingServer.frame_post_draw
        root.get_texture().get_image().save_png(OS.get_environment("EMBER_SCREENSHOTS") + "/" + name + ".png")

func display_settings(main):
    await click(1531,61)
    await expect("流畅")
    await wait_frame(.18)
    await click(709,459)
    await wait_frame(.19)
    var world = root.find_child("ConsoleView",true,false)
    if not world or world.size!=Vector2i(1280,720):
        push_error("Quality change did not reach the live scene")
        quit(1)
        return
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
    if toggles.size() != 3 or not toggles.all(func(box): return box.text == "垂直同步" or box.button_pressed) or not views.any(func(v): return v.name=="ConsoleView" and v.size == Vector2i(1280,720)):
        push_error("Graphics preferences were lost: %s %s" % [toggles.map(func(x):return [x.text, x.button_pressed]),views.map(func(x):return x.size)])
        quit(1)
        return
    print("UI OK: display preferences restored")
    quit(0)

func run():
    root.notify_mouse_entered()
    var main = load("res://Main.tscn").instantiate()
    root.add_child(main)
    await wait_frame(.4)
    await expect("挑战陪练")
    if OS.has_environment("EMBER_PLAYER_TEST"):
        await account_flow()
        return
    await click(1020,733)
    await expect("创建房间")
    await wait_frame(.15)
    await click(1059,307)
    await click(1276,733)
    await expect("可用     30 / 30")
    await click(1342,299)
    await expect("待调整     29 / 30")
    await click(64,55)
    await expect("挑战陪练")
    await click(1148,600)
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
    var board = root.find_children("Piece*", "Node3D", true, false)
    var leaders = root.find_children("Hero*", "Node3D", true, false)
    move(Vector2(800,490))
    await wait_frame(.4)
    var rig = root.find_child("CardStudio",true,false)
    if board.size()!=2 or leaders.size()!=2 or not rig or not rig.find_child("Glass",true,false):
        push_error("Expected two pieces, two leaders and a hover portrait, found %s %s %s" % [board,leaders,rig])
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
    await expect("野性印记 · 选择目标")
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
    var total = int(OS.get_environment("EMBER_COLLECTION_SIZE"))
    await click(1284,55)
    await expect("已收集   %d / %d 张" % [total,total])
    await click(1490,124)
    await expect("已集齐全部卡牌")
    await shot("player-shop")
    # A full account cannot buy again. Leave and re-open the collection.
    await click(1426,50)
    await expect("已收集   %d / %d 张" % [total,total])
    await click(214,54)
    await expect("前往商城")
    await wait_frame(.25)
    await shot("player-collection")
    await click(66,48)
    await click(1276,733)
    await expect("可用     30 / 30")
    fill("套牌名称", "远洋之歌")
    await wait_frame(.25)
    await shot("player-builder")
    await click(1290,829)
    await expect("远洋之歌")
    await click(1148,600)
    await expect("全部保留")
    await click(797,772)
    await expect("第 1 回合")
    await wait_frame(.35)
    await click(1553,48)
    await expect("确认认输？")
    await wait_frame(.15)
    await click(912,482)
    await expect("落败")
    await wait_frame(.65)
    await click(649,694)
    await expect("远洋之歌")
    await click(1424,55)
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
    await expect(OS.get_environment("EMBER_STARTER_NAME"))
    await click(140,62)
    await wait_frame(.2)
    fill("账号", "星海旅人")
    fill("密码", "test-player-pass")
    await click(806,564)
    await expect("星海旅人")
    for i in 11:
        if find_text("远洋之歌"): break
        await click(786,448)
    await expect("远洋之歌")
    print("PASS account, full inventory, persisted deck, concession, history, logout and login")
    root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
