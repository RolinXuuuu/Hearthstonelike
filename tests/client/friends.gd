extends SceneTree

var seat = int(OS.get_environment("FRIEND_SEAT"))
var lethal = OS.get_environment("FRIEND_LETHAL")=="1"
var dir = OS.get_environment("FRIEND_DIR")
var names = ["铸造一席", "铸造二席"]

func _initialize():
    run.call_deferred()

func labels():
    return root.find_children("*", "Label", true, false).filter(func(n): return n.is_visible_in_tree()).map(func(n): return n.text)

func shot(name):
    if DisplayServer.get_name() == "headless": return
    await RenderingServer.frame_post_draw
    if root.get_texture().get_image().save_png(dir.path_join(str(seat)+"-"+name+".png")) != OK:
        push_error("Could not capture "+name)
        quit(1)

func expect(text):
    for i in 240:
        if labels().has(text): return true
        await create_timer(.06).timeout
    await shot("failed")
    push_error("Missing "+text+" on seat "+str(seat)+": "+str(labels()))
    quit(1)
    return false

func click(x,y):
    # A headless window gets no OS pointer-enter event. Route the same local
    # viewport coordinates through _Input and GUI hit-testing in both modes.
    if DisplayServer.get_name() == "headless": root.notify_mouse_entered()
    var at = Vector2(x,y)
    var mouse = InputEventMouseMotion.new()
    mouse.position=at
    mouse.global_position=at
    root.push_input(mouse,true)
    print("Input ",at," hover=",root.gui_get_hovered_control()," viewport=",root.get_visible_rect())
    for down in [true,false]:
        var button=InputEventMouseButton.new()
        button.position=at
        button.global_position=at
        button.button_index=MOUSE_BUTTON_LEFT
        button.pressed=down
        button.button_mask=MOUSE_BUTTON_MASK_LEFT if down else 0
        root.push_input(button,true)
    await create_timer(.28).timeout

func enter(prefix,value):
    for field in root.find_children("*","LineEdit",true,false):
        if field.is_visible_in_tree() and field.placeholder_text.begins_with(prefix):
            field.text=value
            field.text_changed.emit(value)
            return
    push_error("Missing input "+prefix)
    quit(1)

func wait_for_file(name):
    for i in 250:
        if FileAccess.file_exists(dir.path_join(name)): return true
        await create_timer(.08).timeout
    push_error("Missing signal "+name)
    quit(1)
    return false

func run():
    root.add_child(load("res://Main.tscn").instantiate())
    await create_timer(.8).timeout
    await click(157,56)
    if not await expect("账号登录"): return
    await click(800,625)
    if not await expect("创建账号"): return
    enter("账号",names[seat])
    enter("密码","test-friends-pass")
    enter("再次输入","test-friends-pass")
    await click(800,598)
    if not await expect(names[seat]): return
    await create_timer(.53).timeout
    var faction=seat+(2 if lethal else 1)
    for i in faction-1: await click(786,448)
    await click(1020,733)
    if not await expect("创建房间"): return
    if not seat:
        await click(800,418)
        if not await expect("等待对手加入"): return
        await shot("invite")
        var codes=labels().filter(func(t): return t.length()==6 and t.is_valid_int())
        if codes.size()!=1:
            push_error("Room code not displayed")
            quit(1)
            return
        var file=FileAccess.open(dir.path_join("room"),FileAccess.WRITE)
        file.store_string(codes[0])
        file.close()
    else:
        if not await wait_for_file("room"): return
        enter("六位房间码", FileAccess.get_file_as_string(dir.path_join("room")))
        await click(929,521)
    if not await expect("全部保留"): return
    await create_timer(.8+seat*.3).timeout
    await shot("opening")
    await click(800,776)
    if not seat:
        if not await expect("对手暂时离线"): return
        await shot("offline")
    if not await wait_for_file("reconnected"): return
    await create_timer(.6).timeout
    if not await expect("第 1 回合"): return
    if labels().has("对手暂时离线") or labels().has("连接中断，正在重连"):
        push_error("Reconnect banner still present")
        quit(1)
        return
    await shot("recovered")
    var won=seat==(1 if lethal else 0)
    var result="胜利" if won else "落败"
    for turn in range(1,33 if lethal else 5):
        var caption="第 %d 回合" % turn
        for i in 220:
            if labels().has(caption) or labels().has(result): break
            await create_timer(.06).timeout
        if labels().has(result): break
        if not await expect(caption): return
        await create_timer(.4).timeout
        if labels().has("结束回合"):
            if turn>=3:
                await click(964,664)
                if faction==2: await click(800,131)
                await create_timer(.64).timeout
                if turn<=4: await shot("power")
                if labels().has(result): break
            await click(1468,398)
    if not lethal and not await expect("第 5 回合"): return
    if not lethal and seat:
        await create_timer(.47).timeout
        await click(1551,48)
        if not await expect("确认认输？"): return
        await click(910,485)
    if not await expect(result): return
    await create_timer(1.09).timeout
    var medal=root.find_child("Award",true,false)
    var hero=medal.find_child("Laureate%d" % faction,true,false) if medal else null
    if root.find_child("RepeatPractice",true,false) or not hero or not medal.find_child("Insignia",true,false) or \
            absf(hero.find_child("Mask",true,false).rotation_degrees.x-(-11 if won else 26))>.1 or \
            absf(hero.find_child("Gaze",true,false).scale.y-(1. if won else .04))>.01 or \
            absf(medal.find_child("Starboard",true,false).rotation_degrees.z-(10 if won else -26))>.1:
        push_error("Wrong class or pose on "+result)
        quit(1)
        return
    await shot("result")
    await click(800,694)
    if not await expect(names[seat]): return
    if is_instance_valid(medal):
        push_error("Award survived return home")
        quit(1)
        return
    await create_timer(.62).timeout
    await click(1424,55)
    if not await expect("对局记录"): return
    if not await expect(names[1-seat]) or not await expect(result) or not await expect("正常结束" if lethal else "认输"): return
    if root.find_child("Portrait3" if lethal else "Portrait1",true,false)==null or root.find_child("Portrait2",true,false)==null:
        push_error("Wrong class portraits on match history")
        quit(1)
        return
    if labels().count(result)!=1:
        push_error("Duplicate settlement")
        quit(1)
        return
    await create_timer(.32).timeout
    await shot("history")
    print("PASS friends, seat=",seat,", reconnect, skill, ",result,", one history entry")
    root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
