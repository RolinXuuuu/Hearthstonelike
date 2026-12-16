extends SceneTree

var dir=OS.get_environment("WORKSHOP_DIR")

func _initialize():
    run.call_deferred()

func shot(key):
    await RenderingServer.frame_post_draw
    if root.get_texture().get_image().save_png(dir.path_join(key+".png"))!=OK: quit(1)

func fail(message):
    push_error(message)
    quit(1)

func labels():
    return root.find_children("*","Label",true,false).filter(func(n):return n.is_visible_in_tree()).map(func(n):return n.text)

func expect(text):
    for i in 100:
        if labels().has(text): return true
        await create_timer(.05).timeout
    await shot("failed")
    fail("Missing "+text+" at "+str(labels()).left(500))
    return false

func fill(prefix,value):
    for field in root.find_children("*","LineEdit",true,false):
        if field.is_visible_in_tree() and field.placeholder_text.begins_with(prefix):
            field.text=value
            field.text_changed.emit(value)
            return
    fail("Missing field "+prefix)

func pointer(p,kind,pressed=false):
    var e=InputEventMouseMotion.new() if kind=="move" else InputEventMouseButton.new()
    e.position=p*Vector2(root.size)/Vector2(1600,900)
    e.global_position=e.position
    if kind!="move":
        e.button_index=MOUSE_BUTTON_LEFT if kind=="left" else MOUSE_BUTTON_RIGHT
        e.pressed=pressed
    e.button_mask=MOUSE_BUTTON_MASK_LEFT if pressed else 0
    root.push_input(e)

func click(x,y):
    var p=Vector2(x,y)
    pointer(p,"move")
    pointer(p,"left",true)
    pointer(p,"left")
    await create_timer(.26).timeout

func pull(a,b,key):
    pointer(a,"move")
    pointer(a,"left",true)
    for i in 12:
        pointer(a.lerp(b,(i+1)/12.),"move",true)
        await process_frame
    await create_timer(.1).timeout
    var lifted=root.find_child("LiftedCard",true,false)
    if not lifted or not lifted.find_child("Glass",true,false) or not root.find_child("DropZone",true,false): return fail("Missing physical lift: "+key)
    if key=="esc":
        var e=InputEventKey.new()
        e.pressed=true
        e.keycode=KEY_ESCAPE
        root.push_input(e)
    elif key=="focus": root.focus_exited.emit()
    elif key=="right":
        pointer(b,"right",true)
        pointer(b,"right")
    else: await shot(key)
    pointer(b,"left")
    await create_timer(.26).timeout
    if root.find_child("LiftedCard",true,false) or root.find_child("DropZone",true,false): return fail("Gesture leaked: "+key)

func run():
    root.add_child(load("res://Main.tscn").instantiate())
    await create_timer(.77).timeout
    await click(157,56)
    await click(800,625)
    fill("账号","工坊验收员")
    fill("密码","workshop-check")
    fill("再次输入","workshop-check")
    await click(800,598)
    if not await expect("工坊验收员"): return
    await click(1144,55)
    if not await expect("673 种卡牌"): return
    await click(123,832)
    if not await expect("筛选卡牌"): return
    await click(638,296)
    await click(637,432)
    await shot("filters")
    await click(1141,730)
    if not await expect("未找到卡牌"): return
    await click(434,837)
    if not await expect("673 种卡牌"): return
    await click(61,48)
    await click(1276,733)
    if not await expect("可用     30 / 30"): return
    await create_timer(.5).timeout
    var bench=root.find_child("BinderyView",true,false)
    if not bench or bench.find_children("Glass","MeshInstance3D",true,false).size()!=10: return fail("Wrong card count")
    var wheel=bench.find_child("Advance",true,false)
    var angle=wheel.rotation.z
    await shot("bindery")
    await click(681,830)
    if absf(angle-wheel.rotation.z)<.1: return fail("Wheel did not turn")
    await click(442,830)
    var ledger=root.find_child("DeckList",true,false)
    ledger.scroll_vertical=141
    await process_frame
    await click(1342,299)
    if not await expect("待调整     29 / 30"): return
    if root.find_child("DeckList",true,false).scroll_vertical!=141: return fail("List jumped after removal")
    await click(1534,125)
    await click(908,481)
    if not await expect("待调整     0 / 30"): return
    await click(604,52)
    var longest="生命的缚誓者阿莱克丝塔萨"
    fill("搜索卡牌",longest)
    if not await expect("1 种"): return
    await click(145,310)
    if not await expect("待调整     1 / 30"): return
    var title=root.find_child("DeckRow1113183",true,false).get_node("CardTitle")
    if title.text!=longest or title.get_theme_font("font").get_string_size(longest,HORIZONTAL_ALIGNMENT_LEFT,-1,title.get_theme_font_size("font_size")).x>title.size.x:
        return fail("Clipped title")
    pointer(Vector2(780,762),"move")
    await create_timer(.35).timeout
    await shot("long-title")
    await click(1342,299)
    await click(466,52)
    fill("搜索卡牌","冰风雪人")
    if not await expect("1 种"): return
    await create_timer(.44).timeout
    var source=Vector2(145,310)
    var end=Vector2(1340,430)
    pointer(source,"move")
    await create_timer(.35).timeout
    if not root.find_child("Inspection",true,false): return fail("No print preview")
    await shot("inspect")
    for cancel in ["right","esc","focus","miss"]:
        await pull(source,Vector2(940,846) if cancel=="miss" else end,cancel)
        if not await expect("待调整     0 / 30"): return
    await pull(source,end,"add")
    if not await expect("待调整     1 / 30"): return
    if not bench.find_child("Vial4",true,false).visible or bench.find_child("Vial7",true,false).visible: return fail("Wrong cost bin")
    pointer(source,"move")
    pointer(source,"left",true)
    pointer(source+Vector2(3,3),"move",true)
    pointer(source+Vector2(3,3),"left")
    if not await expect("待调整     2 / 30"): return
    await pull(source,end,"limit")
    if not await expect("同名牌限两张"): return
    await pull(Vector2(1340,298),Vector2(657,319),"remove")
    if not await expect("待调整     1 / 30"): return
    await click(1350,298)
    if not await expect("待调整     0 / 30"): return
    if bench.find_child("Vial4",true,false).visible: return fail("Empty cost bin still lit")
    await click(136,830)
    fill("粘贴套牌码","HL1-???")
    if not await expect("套牌码长度错误"): return
    await click(622,702)
    if not await expect("待调整     0 / 30"): return
    await click(136,830)
    fill("粘贴套牌码",OS.get_environment("DECK_SAMPLE"))
    if not await expect("30 / 30     ·     可用"): return
    await create_timer(.3).timeout
    await shot("code")
    await click(981,703)
    if not await expect("可用     30 / 30"): return
    fill("套牌名称","铸造回环")
    await click(1310,831)
    if not await expect("铸造回环"): return
    await click(1148,600)
    for i in 2:
        if not await expect("全部保留"): return
        await create_timer(.75).timeout
        if root.find_child("Award",true,false) or root.find_child("Action0",true,false) or is_instance_valid(bench): return fail("Stale page")
        await shot("deal%d"%i)
        await click(800,774)
        if not await expect("第 1 回合"): return
        await create_timer(.93).timeout
        await click(1550,48)
        if not await expect("确认认输？"): return
        await click(907,485)
        if not await expect("落败"): return
        await create_timer(1.15).timeout
        await shot("result%d"%i)
        await click(960 if i==0 else 645,695)
    if not await expect("铸造回环"): return
    await click(1424,55)
    if not await expect("对局记录"): return
    if labels().count("铸造回环")!=2 or labels().count("落败")!=2: return fail("Unexpected history: "+str(labels()))
    await shot("history")
    print("PASS workshop, collection, model, drag, cancel, code, account, rematch, history")
    root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
