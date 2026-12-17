extends SceneTree

var dir=OS.get_environment("WORKSHOP_DIR")

func _initialize():
    run.call_deferred()

func shot(key):
    if DisplayServer.get_name()=="headless": return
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
    e.position=p
    e.global_position=e.position
    if kind!="move":
        e.button_index=MOUSE_BUTTON_LEFT if kind=="left" else MOUSE_BUTTON_RIGHT
        e.pressed=pressed
    e.button_mask=(MOUSE_BUTTON_MASK_RIGHT if kind=="right" else MOUSE_BUTTON_MASK_LEFT) if pressed else 0
    root.push_input(e,true)

func click(x,y):
    var p=Vector2(x,y)
    pointer(p,"move")
    pointer(p,"left",true)
    pointer(p,"left")
    await create_timer(.26).timeout

func right(x,y):
    var at=Vector2(x,y)
    pointer(at,"move")
    pointer(at,"right",true)
    pointer(at,"right")
    pointer(Vector2(844,686),"move")
    await create_timer(.45).timeout

func print_title():
    var label=root.find_child("PrintName",true,false)
    return label.text if label else ""

func deck_page():
    var ids=root.find_children("Library*","Button",true,false).filter(func(b):return b.is_visible_in_tree()).map(func(b):return str(b.name))
    var notes=labels().filter(func(t):return t.ends_with(" 种") or t.contains("  /  ") or t.begins_with("待调整"))
    var names=root.find_children("*","LineEdit",true,false).filter(func(f):return f.is_visible_in_tree() and f.placeholder_text=="套牌名称").map(func(f):return f.text)
    return [ids,notes,names]

func filtered_inspection():
    fill("套牌名称","翻页草稿")
    var unfiltered=deck_page()
    await click(202,129) # Neutral cards only.
    var first=deck_page()
    if first[1]==unfiltered[1]: return fail("Filter did not change the card count")
    await click(681,830)
    var before=deck_page()
    if before[0].size()!=10 or before[0]==first[0] or before[2]!=["翻页草稿"]: return fail("Missing second filtered page or unsaved name")
    if not before[1].has("待调整     29 / 30"): return fail("Lost draft before viewing")
    var list=root.find_child("DeckList",true,false)
    var rows=list.find_children("*","Label",true,false).map(func(n):return n.text)
    await right(145,310)
    if print_title()=="": return fail("Missing filtered-page inspection")
    await click(1445,100)
    if root.find_child("InspectionRoom",true,false) or root.find_child("Inspection",true,false): return fail("Stale inspection layer")
    if before!=deck_page() or not is_instance_valid(list) or list.find_children("*","Label",true,false).map(func(n):return n.text)!=rows:
        return fail("Inspection reset the page, filter or unsaved deck")
    await click(1004,830)
    if deck_page()!=unfiltered: return fail("Clear filter did not restore the library")
    print("PASS inspection keeps filtered page, draft name and all 29 cards")
    return true

func test_mount():
    await right(1148,263)
    var view=root.find_child("OrreryView",true,false)
    if not view or print_title()=="": return fail("Home display did not open")
    var spindle=view.find_child("Spindle",true,false)
    if not spindle or not spindle.has_node("Reverse"): return fail("Missing reverse")
    var start=Vector2(470,422)
    pointer(start,"move")
    pointer(start,"left",true)
    for i in 20:
        pointer(start+Vector2(5*i,2*i),"move",true)
        await process_frame
    pointer(start+Vector2(95,38),"left")
    await create_timer(.24).timeout
    if absf(spindle.rotation.y)<.48: return fail("Locked spindle")
    await shot("tilted")
    await click(438,798)
    await create_timer(.38).timeout
    print("Flip: ",spindle.get_path()," axis=",spindle.basis.z.normalized()," mouse=",root.get_mouse_position())
    if spindle.basis.z.normalized().z>-.99: return fail("Flip did not reach reverse")
    await shot("reverse")
    await click(514,798)
    await create_timer(.38).timeout
    if spindle.basis.z.normalized().z<.99: return fail("Reset did not restore print")
    await right(780,645)
    if is_instance_valid(view): return fail("Modal not released")
    await right(450,682)
    if print_title()!="重整护甲": return fail("Wrong hero power")
    await click(1445,100)
    return true

func test_collection():
    fill("搜索卡牌","工匠大师欧沃斯巴克")
    if not await expect("1 种卡牌"): return false
    await click(170,285)
    await create_timer(.37).timeout
    if print_title()!="工匠大师欧沃斯巴克" or not root.find_child("Follow9240",true,false): return fail("Missing transform candidates")
    await shot("orrery")
    await click(1107,656)
    if print_title()!="魔暴龙": return fail("Wrong form")
    await shot("source")
    await click(1180,661)
    if print_title()!="工匠大师欧沃斯巴克" or root.find_child("ParentPrint",true,false): return fail("Cycle not collapsed")
    await click(1253,655)
    if print_title()!="松鼠": return fail("Second form is missing")
    await right(900,650)
    if print_title()!="工匠大师欧沃斯巴克": return fail("Right-click lost original")
    await click(1445,100)
    if not await expect("1 种卡牌"): return false
    fill("搜索卡牌","玛洛加尔领主")
    await click(172,286)
    await create_timer(.25).timeout
    var group=root.find_child("PrintClass",true,false)
    var text=root.find_child("PrintRules",true,false)
    if not group or not group.text.contains("邪恶") or not text or text.get_line_count()>text.get_visible_line_count(): return fail("Runes or rules missing")
    await shot("runes")
    await click(1445,100)
    fill("搜索卡牌","")
    await click(392,51)
    await right(172,286)
    if print_title()=="": return fail("No shop inspection")
    await click(1445,100)
    await click(205,51)
    return true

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

func bindings():
    var counts=[0,0,0,0,0,0,0,0]
    var signals=["pressed","button_down","button_up","mouse_entered","mouse_exited","gui_input","toggled"]
    for button in root.find_children("*","BaseButton",true,false):
        counts[0]+=1
        for n in signals.size():
            counts[n+1]+=button.get_signal_connection_list(signals[n]).size()
    print("Home bindings ",counts)
    return counts

func run():
    if DisplayServer.get_name()=="headless": root.notify_mouse_entered()
    root.add_child(load("res://Main.tscn").instantiate())
    await create_timer(.77).timeout
    if not await test_mount(): return
    await click(157,56)
    await click(800,625)
    fill("账号","工坊验收员")
    fill("密码","workshop-check")
    fill("再次输入","workshop-check")
    await click(800,598)
    if not await expect("工坊验收员"): return
    await click(1144,55)
    if not await expect("673 种卡牌"): return
    if not await test_collection(): return
    await click(123,832)
    if not await expect("筛选卡牌"): return
    if labels().has("状态"): return fail("Unexpected card status filter")
    await click(638,330)
    await click(637,466)
    await shot("filters")
    await click(1141,700)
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
    await right(1342,299)
    if print_title()=="": return fail("No deck row inspection")
    await click(1445,100)
    if ledger.scroll_vertical!=141: return fail("Lost scroll after inspection")
    await click(1342,299)
    if not await expect("待调整     29 / 30"): return
    if root.find_child("DeckList",true,false).scroll_vertical!=141: return fail("List jumped after removal")
    if not await filtered_inspection(): return
    await click(1534,125)
    await click(908,481)
    if not await expect("待调整     0 / 30"): return
    var longest="生命的缚誓者阿莱克丝塔萨"
    fill("搜索卡牌",longest)
    if not await expect("1 种"): return
    await right(145,310)
    if print_title()!=longest: return fail("Wrong long title")
    await shot("long-print")
    await click(1445,100)
    await click(145,310)
    if not await expect("待调整     1 / 30"): return
    var title=root.find_child("DeckRow1113183",true,false).get_node("CardTitle")
    if title.text!=longest or title.get_theme_font("font").get_string_size(longest,HORIZONTAL_ALIGNMENT_LEFT,-1,title.get_theme_font_size("font_size")).x>title.size.x:
        return fail("Clipped title")
    pointer(Vector2(780,762),"move")
    await create_timer(.35).timeout
    await shot("long-title")
    await click(1342,299)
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
    var cycles=int(OS.get_environment("WORKSHOP_CYCLES"))
    var rounds=cycles if cycles else 2
    await create_timer(.45).timeout
    var before=bindings()
    if not before[0] or not before[1]: return fail("No home button bindings found")
    for i in rounds:
        if i==0 or cycles: await click(1148,600)
        if not await expect("全部保留"): return
        await create_timer(.75).timeout
        if root.find_child("Award",true,false) or root.find_child("Action0",true,false) or is_instance_valid(bench): return fail("Stale page")
        var previous=[]
        if cycles:
            for button in root.find_children("*","BaseButton",true,false):
                previous.append(button.get_instance_id())
            if previous.is_empty(): return fail("No opening buttons")
        await shot("deal%d"%i)
        await click(800,774)
        if not await expect("第 1 回合"): return
        await create_timer(.93).timeout
        if cycles:
            for button in root.find_children("*","BaseButton",true,false):
                previous.append(button.get_instance_id())
        await click(1550,48)
        if not await expect("确认认输？"): return
        await click(907,485)
        if not await expect("落败"): return
        await create_timer(1.15).timeout
        await shot("result%d"%i)
        if cycles:
            for button in root.find_children("*","BaseButton",true,false):
                previous.append(button.get_instance_id())
        await click(960 if not cycles and i==0 else 645,695)
        if cycles:
            if not await expect("铸造回环"): return
            await create_timer(.45).timeout
            for old in previous:
                if is_instance_id_valid(old): return fail("Retained button after match "+str(i+1))
            if bindings()!=before: return fail("Changed bindings after match "+str(i+1))
    if not await expect("铸造回环"): return
    await click(1424,55)
    if not await expect("对局记录"): return
    var page=1
    var unread=rounds
    while unread>0:
        if not await expect("第 %d 页"%page): return
        var rows=min(8,unread)
        if labels().count("铸造回环")!=rows or labels().count("落败")!=rows:
            return fail("Unexpected history: "+str(labels()))
        unread-=rows
        page+=1
        if unread>0: await click(922,836)
    await shot("history")
    print("PASS workshop, collection, model, drag, cancel, code, account, rematch, history")
    root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)
