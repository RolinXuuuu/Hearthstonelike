extends SceneTree

func _initialize():
    run.call_deferred()

func screenshot(name):
    if DisplayServer.get_name()=="headless": return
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
    e.position = at
    e.global_position = e.position
    if kind != "move":
        e.button_index = MOUSE_BUTTON_RIGHT if kind == "right" else MOUSE_BUTTON_LEFT
        e.pressed = held
    e.button_mask = (MOUSE_BUTTON_MASK_RIGHT if kind == "right" else MOUSE_BUTTON_MASK_LEFT) if held else 0
    root.push_input(e,true)

func drag(start, end):
    pointer(start, "move")
    pointer(start, "left", true)
    for i in 16:
        pointer(start.lerp(end, (i+1)/16.), "move", true)
        await create_timer(.018).timeout

func click(point):
    pointer(point, "move")
    pointer(point, "left", true)
    pointer(point, "left")

func leader_health():
    var hp = root.find_children("Hp", "Label", true, false).filter(func(n): return n.global_position.y < 200 and n.is_visible_in_tree())
    return int(hp[0].text) if hp.size() == 1 else -1

func spell():
    var aim = Vector2(800,131)
    for seq in 3:
        var key = ["fire", "ice", "skip"][seq]
        await drag(Vector2(638+seq*73,815),aim)
        pointer(aim,"left")
        pointer(Vector2(268,654),"move")
        var found = false
        var lifted = false
        for i in 120:
            await process_frame
            var card = root.find_child("Played"+str(400+seq),true,false)
            if card!=null and card.position.y<570 and not lifted:
                var rig=card.find_child("FlightStudio",true,false)
                if not rig or not rig.find_child("Glass",true,false) or not rig.find_child("Inscriptions",true,false):
                    return fail("Flat card in flight")
                var labels=card.find_child("Typeset",true,false).find_children("*","Label",true,false).map(func(n):return n.text)
                if not labels.has("寒冰箭" if seq==1 else "火球术"): return fail("Incorrect flight face")
                var slot = root.find_child("Hand"+str(400+seq),true,false)
                if slot!=null and slot.visible: return fail("Two copies of the played card")
                if seq==0:
                    var twin = root.find_child("Hand402",true,false)
                    if not twin.visible or twin.position.x>=848: return fail("Wrong twin left the hand")
                    await screenshot("release")
                lifted=true
            var flight = root.find_child("SpellFlight",true,false)
            if flight == null or flight.material.get_shader_parameter("progress") < .60: continue
            if flight.material.get_shader_parameter("cryo") != (seq==1): return fail("Incorrect school")
            if leader_health() != [19,15,12][seq] or root.find_child("StatDelta",true,false) != null: return fail("Premature hit")
            if root.find_children("SpellFlight*", "ColorRect",true,false).size()!=1: return fail("Duplicate launch")
            found = true
            if seq != 2: await screenshot(key+"-flight")
            break
        if not found: return fail("Missing bolt: "+key)
        if not lifted: return fail("No card left the hand: "+key)
        if seq == 2:
            var event = InputEventKey.new()
            event.keycode = KEY_SPACE
            event.pressed = true
            Input.parse_input_event(event)
            await create_timer(.16).timeout
            event = event.duplicate()
            event.pressed = false
            Input.parse_input_event(event)
        else:
            for i in 120:
                if root.find_child("SpellContact",true,false)!=null: break
                await process_frame
            await create_timer(.097).timeout
            var amount = root.find_child("StatDelta",true,false)
            if amount == null or amount.text != ["−4","−3"][seq]: return fail("Spell damage incorrect")
            await screenshot(key+"-hit")
        if leader_health() != [15,12,6][seq]: return fail("Failed to settle damage: "+key)
        if seq == 2 and root.find_child("StatDelta",true,false)!=null: return fail("Skip still played damage")
        await create_timer(.70 if seq!=2 else .12).timeout
        if root.find_child("SpellFlight",true,false)!=null or root.find_child("SpellContact",true,false)!=null or root.find_child("Played*",true,false)!=null:
            return fail("Spell leaked after "+key)
        if root.find_child("FlightStudio",true,false)!=null: return fail("Orphaned print world")
        if seq == 1:
            var hero = root.find_child("Hero11",true,false)
            if not hero or hero.find_child("Mask",true,false).material_override.get_shader_parameter("ice") != 1.: return fail("Missing freeze")
    print("PASS spell, fire, armor, frost, delayed damage, fast-forward, cleanup")
    quit(0)

func mana(stage):
    var rail = stage.find_child("LocalMana",true,false)
    var foe = stage.find_child("RivalMana",true,false)
    for tray in [rail,foe]:
        if not tray or tray.find_children("Prism*","MeshInstance3D",true,false).size()!=10: return fail("Missing physical sockets")
    var locks = func(): return rail.find_children("Lock*","MeshInstance3D",true,false).filter(func(n): return n.visible).size()
    if locks.call()!=2 or not rail.find_child("Lock5",true,false).visible: return fail("Missing overload locks")
    var bonus = rail.find_child("Prism7",true,false)
    if bonus.material_override.get_shader_parameter("bright").r < .9 or not bonus.visible: return fail("Bonus mana hidden by overload")
    if rail.find_child("Prism8",true,false).visible or foe.find_child("Prism9",true,false).visible: return fail("Unearned mana")
    if foe.find_child("Prism2",true,false).position.z>=foe.find_child("Prism0",true,false).position.z: return fail("Spent gem not recessed")
    await screenshot("bonus")
    click(Vector2(1468,398))
    var moved=false
    for i in 40:
        await create_timer(.017).timeout
        if absf(rail.find_child("Prism5",true,false).rotation.y)>.1: moved=true
    if not moved or locks.call()!=1 or not rail.find_child("Lock7",true,false).visible: return fail("Refill failed")
    if rail.find_child("Prism5",true,false).position.z<.19: return fail("Old lock did not recharge")
    await screenshot("refill")
    print("PASS mana, rival, temporary charge, overload, animated refill")
    quit(0)

func clock(stage):
    var cap = stage.find_child("Plunger",true,false)
    var wheel = stage.find_child("Ratchet",true,false)
    var needle = stage.find_child("Needle",true,false)
    var latch = stage.find_child("Catch",true,false)
    if cap==null or wheel==null or needle==null or latch==null: return fail("Missing turn mechanism")
    var at = Vector2(1468,398)
    var initial = needle.rotation.z
    var start = latch.position.y
    pointer(at,"move")
    await create_timer(.19).timeout
    if cap.position.z<.08 or absf(needle.rotation.z-initial)<.005: return fail("Hover or seconds hand stalled")
    await screenshot("ready")
    pointer(at,"left",true)
    await create_timer(.16).timeout
    if cap.position.z>-.08: return fail("Plunger failed to depress")
    await screenshot("pressed")
    pointer(at,"left")
    await create_timer(.85).timeout
    if not root.find_child("EndTurn",true,false).disabled or absf(wheel.rotation.z)<1.55 or latch.position.y<start+.12:
        return fail("Turn failed to lock")
    if int(root.find_child("TurnSeconds",true,false).text)>10: return fail("Timer did not resync")
    if stage.find_child("Dial",true,false).material_override.get_shader_parameter("enamel").r < .4: return fail("Low time warning missing")
    click(at)
    await create_timer(.3).timeout
    await screenshot("rival")
    print("PASS clock, hover, press, opponent lock, low time, no extra request")
    quit(0)

func rival():
    for hidden in [false,true]:
        var name="ConcealedPlay" if hidden else "RivalPlay"
        click(Vector2(1468,398))
        pointer(Vector2(288,680),"move")
        var seen=false
        var sampled=false
        var angles=[]
        for i in 260:
            await process_frame
            var sheet=root.find_child(name,true,false)
            if not sheet:
                if seen: break
                continue
            seen=true
            var world=sheet.get_node("FlightStudio")
            var face=world.find_child("Print*",true,false)
            if hidden:
                if face or sheet.get_node_or_null("Typeset") or world.find_child("Glass",true,false) or not world.get_node_or_null("Reverse"):
                    return fail("Rival secret created a face")
            elif not face or not face.get_node_or_null("Inscriptions"): return fail("Public card not printed")
            angles.append((world.get_node("Reverse") if hidden else face).rotation.y)
            if not sampled and sheet.position.y>230 and absf(sheet.rotation)<.03:
                await screenshot(name)
                sampled=true
        if not sampled or angles.max()-angles.min()<.46: return fail("Missing relief motion: "+name)
        if root.find_child("FlightStudio",true,false): return fail("Leaked flight world")
    print("PASS rival, public 3D reveal, hidden reverse only, cleanup")
    root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)

func powers(stage):
    for id in range(1,12):
        await create_timer(.28).timeout
        var at=Vector2(964,664)
        var socket=stage.find_child("LocalPower",true,false)
        if not socket or absf(socket.get_node("Hinge").rotation.y)>.01: return fail("Missing fresh seal: "+str(id))
        if id==2 or id==5:
            var target=Vector2(800,131 if id==2 else 664)
            await drag(at,target)
            pointer(target,"left")
        else: click(at)
        pointer(Vector2(272,674),"move")
        var cue=null
        for i in 120:
            await process_frame
            cue=socket.get_node_or_null("Invocation"+str(id))
            if cue and cue.get_node("Corona").material_override.get_shader_parameter("phase")>=.34: break
        if not cue or cue.get_node("RaisedInlay").scale.x<1.9: return fail("Missing inlay: "+str(id))
        var players=root.find_children("*","AudioStreamPlayer",true,false).filter(func(c):
            return c.playing and c.stream.resource_path.ends_with("sfx_f1_power_"+str(id)+".ogg"))
        if players.size()!=1: return fail("Missing or doubled class cue: "+str(id))
        await screenshot("power-"+str(id))
        if id==10:
            var key=InputEventKey.new()
            key.keycode=KEY_SPACE
            key.pressed=true
            Input.parse_input_event(key)
            await create_timer(.075).timeout
            if is_instance_valid(cue): return fail("Fast-forward left a raised inlay")
            key=key.duplicate()
            key.pressed=false
            Input.parse_input_event(key)
        await create_timer(.69).timeout
        if is_instance_valid(cue) or absf(socket.get_node("Hinge").rotation.y)<3.12: return fail("Did not settle: "+str(id))
        var cost="9/10" if id==10 else "8/10"
        if not root.find_children("*","Label",true,false).any(func(l):return l.text==cost): return fail("Mana mismatch")
        print("PASS power ",id," raised, audio, cost, lock, disposal")
        click(Vector2(1468,398))
        pointer(Vector2(272,674),"move")
    for i in 32:
        await process_frame
        if stage.find_child("Invocation*",true,false): return fail("Replayed power on recovery")
    print("PASS powers 11/11, recovery")
    root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)

func seal(stage):
    var socket = stage.find_child("LocalPower",true,false)
    var hinge = socket.get_node("Hinge")
    var ring = socket.find_child("Escapement",true,false)
    var rest = socket.position.z
    if hinge.find_child("Insignia",true,false) == null or absf(hinge.rotation.y) > .01: return fail("Missing face")
    var point = Vector2(964,664)
    pointer(point,"move")
    await create_timer(.17).timeout
    if socket.position.z <= rest: return fail("Seal did not lift")
    click(point)
    pointer(Vector2(330,687),"move")
    var raised = false
    for i in 130:
        await create_timer(.012).timeout
        if hinge.position.z > .16: raised = true
        if raised and absf(hinge.rotation.y) > 3.12: break
    await create_timer(.21).timeout
    if not raised or absf(ring.rotation.z) < .69 or absf(hinge.rotation.y)<3.12: return fail("Seal did not flip")
    await screenshot("locked")
    click(Vector2(1468,399))
    await create_timer(.85).timeout
    if absf(hinge.rotation.y) > .01 or absf(ring.rotation.z) > .01: return fail("Power failed to refresh")
    await screenshot("refreshed")
    print("PASS seal, raised, locked, refreshed")
    quit(0)

func positions(stage):
    var xs = []
    for node in stage.find_children("Piece*", "Node3D", true, false):
        if node.position.y < 0: xs.append(roundi(800 + node.position.x * 100))
    xs.sort()
    return xs

func widget_ids():
    var ids={}
    for button in root.find_children("*","Button",true,false):
        var key=String(button.name)
        if button.is_visible_in_tree() and (key.begins_with("Hand") or key.begins_with("Unit")):
            if ids.has(key): return {}
            ids[key]=button.get_instance_id()
    return ids

func reuse():
    var original=widget_ids()
    if original.size()!=16 or original.get("Hand200")==original.get("Hand201"):
        return fail("Missing or shared initial controls")
    for i in 180:
        if root.find_children("*","Label",true,false).any(func(label):return label.text=="对手暂时离线"): break
        await create_timer(.02).timeout
    if not root.find_children("*","Label",true,false).any(func(label):return label.text=="对手暂时离线"):
        return fail("Missing connection update")
    if original!=widget_ids(): return fail("A connection update rebuilt the table")
    var last=original
    for i in range(1,6):
        click(Vector2(1468,398))
        for j in 120:
            if root.find_children("*","Label",true,false).any(func(label):return label.text=="第 %d 回合"%(12+i*2)): break
            await create_timer(.025).timeout
        await process_frame
        var now=widget_ids()
        if now.is_empty(): return fail("Duplicate controls")
        if i<5 and now.get("Hand201")!=original["Hand201"]: return fail("Reassigned a surviving card")
        if i==1 and (now.has("Hand200") or now.size()!=15 or now.get("Unit11")!=original.get("Unit11")):
            return fail("Failed to reuse stable entities")
        if i==2 and (not now.has("Unit11") or now["Unit11"]==last.get("Unit11")): return fail("Stale transformed print")
        if i==3 and (now.has("Unit11") or not now.has("Unit31")): return fail("Rebirth reused the previous identity")
        if i==4 and (now.has("Unit31") or not now.has("Hand303")): return fail("Card did not return to hand")
        if i==5 and (now.size()!=15 or now.get("Hand201")==last.get("Hand201")): return fail("Recovery missed full sync")
        last=now
    print("PASS reuse, connection, duplicate cards, transform, rebirth, bounce and recovery")
    quit(0)

func placement(stage):
    var surviving=widget_ids().get("Hand302")
    var first = Vector2(690,814)
    var slot = Vector2(800,498)
    var victim = Vector2(329,300)
    var before = positions(stage)
    if before.size() != 4: return fail("Expected four friendly units")
    await drag(first, slot)
    await create_timer(.21).timeout
    if positions(stage) != [486,643,957,1114]: return fail("Incorrect insertion gap: " + str(positions(stage)))
    await screenshot("insertion")
    pointer(slot, "right", true)
    pointer(slot, "right")
    pointer(slot, "left")
    await create_timer(.2).timeout
    if before != positions(stage) or root.find_child("LandingPad",true,false) != null: return fail("Failed to undo gap")
    await drag(first, victim)
    pointer(victim, "left")
    await create_timer(.1).timeout
    if before != positions(stage): return fail("Invalid placement changed formation")
    await drag(first, slot)
    pointer(slot, "left")
    pointer(victim, "move")
    await create_timer(.23).timeout
    await screenshot("battlecry")
    var key = InputEventKey.new()
    key.keycode = KEY_ESCAPE
    key.pressed = true
    root.push_input(key)
    key = key.duplicate()
    key.pressed = false
    root.push_input(key)
    await create_timer(.18).timeout
    if before != positions(stage): return fail("Escape left a stale target or gap")
    await drag(first, slot)
    pointer(slot, "left")
    pointer(victim, "move")
    await create_timer(.28).timeout
    click(victim)
    await create_timer(.85).timeout
    if positions(stage) != [486,643,800,957,1114]: return fail("Targeted summon did not occupy chosen position")
    if not surviving or widget_ids().get("Hand302")!=surviving: return fail("Replaced second card after index shift")
    click(Vector2(793,814))
    pointer(Vector2(1250,510), "move")
    await create_timer(.28).timeout
    click(Vector2(1250,510))
    await create_timer(.83).timeout
    if positions(stage).size() != 6 or root.find_child("LandingPad",true,false) != null: return fail("Click placement failed")
    await screenshot("placed")
    print("PASS placement, right-click, invalid row, Escape, locked position, battlecry, click")
    quit(0)

func examine(slot, name, target=""):
    pointer(Vector2(274,658),"move")
    await process_frame
    pointer(Vector2(83,202+78*slot),"move")
    await create_timer(.33).timeout
    var detail=root.find_child("ActionDetail",true,false)
    if not detail: return false
    var lines=detail.find_children("*","Label",true,false).map(func(n):return n.text)
    if name=="secret":
        return not detail.find_child("Typeset",true,false) and lines.size()==1 and lines[0].contains("对手   布置奥秘")
    return lines.has(name) and (target=="" or lines.has("目标   "+target))

func journal(stage):
    var guide=stage.find_child("Runner",true,false)
    if not guide or stage.find_children("Memory*","MeshInstance3D",true,false).size()!=6: return fail("Rail not mounted")
    var top=guide.position.y
    await screenshot("rail")
    if not await examine(0,"恐狼前锋","石牙野猪"): return fail("Attack detail mismatch")
    await screenshot("detail")
    if not await examine(1,"secret"): return fail("Hidden identity reached action rail")
    await screenshot("hidden")
    var wheel=InputEventMouseButton.new()
    wheel.position=Vector2(83,280)
    wheel.global_position=wheel.position
    wheel.button_index=MOUSE_BUTTON_WHEEL_DOWN
    wheel.pressed=true
    root.push_input(wheel,true)
    await create_timer(.29).timeout
    if guide.position.y>=top-.2: return fail("No wheel travel")
    click(Vector2(83,650))
    await create_timer(.27).timeout
    if not await examine(5,"火球术"): return fail("Oldest action is missing")
    click(Vector2(1468,398))
    await create_timer(.82).timeout
    if not await examine(5,"火球术"): return fail("New action displaced old selection")
    for i in 3:
        click(Vector2(83,144))
        await create_timer(.24).timeout
    if not await examine(0,"冰风雪人"): return fail("Missing newest action")
    click(Vector2(1468,398))
    await create_timer(.79).timeout
    if not await examine(0,"冰风雪人"): return fail("Lost journal on restore")
    if not await examine(1,"恐狼前锋"): return fail("Repeated journal on restore")
    pointer(Vector2(265,640),"move")
    await create_timer(.23).timeout
    if root.find_child("ActionDetail",true,false): return fail("Leaked journal preview")
    print("PASS journal, ordered sources, targets, secrecy, scroll, anchor, restore and disposal")
    root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)

func carving_poses(stage):
    var actions=["Spawn","Idle","Attack","Hit","Block","Death"]
    var sheet=Image.create_empty(6*202,4*202,false,Image.FORMAT_RGB8)
    var ids=[1000648,1069668,1000090,1069542]
    var unique=[]
    for row in ids.size():
        var model=stage.find_child("Sculpt"+str(ids[row]),true,false)
        var rig=model.get_node("CarvingMotion")
        var face=model.find_child("Face",true,false)
        var torso=model.find_child("Torso",true,false)
        var trim=face.get_node("Detail")
        var center=stage.get_camera_3d().unproject_position(model.global_position)
        rig.set_process(false)
        rig.call("Freeze",true)
        rig.call("Rest")
        var resting=face.transform
        rig.call("_Process",.7)
        if face.transform!=resting: return fail("Idle moved under ice")
        rig.call("Freeze",false)
        for i in actions.size():
            rig.call("Rest")
            var initial=[face.transform,torso.transform,trim.transform]
            rig.call("Play",actions[i],1.)
            rig.call("_Process",[.07,.64,.23,.033,.044,.24][i])
            if face.transform==initial[0] or torso.transform==initial[1] or trim.transform==initial[2]:
                return fail("Stuck joint %d %s" % [ids[row],actions[i]])
            if i==2:
                var strike=Vector3i(face.rotation_degrees.round())
                if unique.has(strike): return fail("Duplicate attack pose")
                unique.append(strike)
            await RenderingServer.frame_post_draw
            var frame=stage.get_texture().get_image().get_region(Rect2i(Vector2i(center)-Vector2i(101,101),Vector2i(202,202)))
            frame.convert(Image.FORMAT_RGB8)
            sheet.blit_rect(frame,Rect2i(0,0,202,202),Vector2i(i*202,row*202))
        rig.call("Rest")
        if absf(face.rotation_degrees.x)>3 or absf(face.position.y)>.06: return fail("Did not reset death")
    if sheet.save_png(OS.get_environment("BATTLE_SHOTS").path_join("poses.png"))!=OK: return fail("Pose export")
    print("PASS poses, 4 sculptures, 24 postures, freeze, thaw, rest")
    quit(0)

func melee(stage):
    var units=stage.find_children("Piece*","Node3D",true,false).filter(func(n): return n.position.y<0)
    units.sort_custom(func(a,b):return a.position.x<b.position.x)
    if units.size()!=4: return fail("Expected four allied carvings")
    for i in 4:
        var piece=units[i]
        var source=Vector2(800+157*(i-1.5),494)
        var dest=Vector2(800,131 if i in [0,3] else 300)
        var face=piece.find_child("Face",true,false)
        var home=piece.position
        if i==0:
            await drag(source,Vector2(1154,359))
            await create_timer(.1).timeout
            if face.rotation_degrees.y<9 or face.position.z<.05: return fail("No aiming movement")
            pointer(dest,"right",true)
            pointer(dest,"right")
            pointer(dest,"left")
            await create_timer(.31).timeout
            if absf(face.rotation_degrees.y)>5 or absf(face.position.z)>.025: return fail("Aim survived cancellation")
        await drag(source,dest)
        await create_timer(.10).timeout
        await screenshot("aim-"+str(i))
        pointer(dest,"left")
        pointer(Vector2(288,654),"move")
        var travel=0.
        var hit=false
        var contact=false
        for frame in 150:
            await process_frame
            var dist=piece.position.distance_to(home)
            travel=maxf(dist,travel)
            var wake=stage.get_node_or_null("StrikeWake")
            if wake and wake.visible and not hit and dist>.55:
                var direction=Vector2(dest.x-source.x,source.y-dest.y).normalized()
                if direction.dot(Vector2.from_angle(wake.rotation.z))<.999: return fail("Reversed trail")
                if wake.material_override.get_shader_parameter("arms")!=[2,3,4,1][i]: return fail("Wrong carving trail")
                hit=true
                await screenshot("strike-"+str(i))
            if wake and wake.visible and not contact and wake.material_override.get_shader_parameter("phase")>.59:
                contact=true
                await screenshot("collision-"+str(i))
            if hit and dist<.01: break
        if not hit or not contact or travel<1. or piece.position.distance_to(home)>.02: return fail("Did not lunge and return: "+str(i))
        await create_timer(.38).timeout
        if stage.get_node("StrikeWake").visible: return fail("Strike lingered")
        if absf(face.position.z)>.028: return fail("Pose stuck after strike")
    if leader_health()!=17: return fail("Final armor or health mismatch: "+str(leader_health()))
    await screenshot("settled")
    print("PASS melee, drag cancel, four directed wakes, contact, block, retaliation, armor, return")
    quit(0)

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

func wind(stage):
    var at=Vector2(145,817)
    var key=stage.find_child("WindingKey",true,false)
    var wheel=stage.find_child("ClockWestSouth",true,false)
    var vanes=stage.find_child("Shutters",true,false)
    var light=stage.find_child("Conduit",true,false).material_override
    var outside=Vector2(282,677)
    pointer(at,"move")
    await create_timer(.15).timeout
    if key.position.z<.03: return fail("No pressure response")
    pointer(at,"left",true)
    await create_timer(.16).timeout
    if key.position.z>-.15: return fail("No key travel")
    await screenshot("wound")
    var rest=wheel.rotation.z
    pointer(at,"left")
    pointer(outside,"move")
    await create_timer(.42).timeout
    if not vanes.visible or absf(rest-wheel.rotation.z)<1.2 or light.get_shader_parameter("phase")>.6:
        return fail("Missing escapement or light")
    await screenshot("escapement")
    # The PNG write can consume the next frame's entire time budget.
    await process_frame
    if DisplayServer.get_name()=="headless": await process_frame
    else: await RenderingServer.frame_post_draw
    click(at)
    if light.get_shader_parameter("phase")!=0.: return fail("Key did not retrigger")
    await create_timer(.1).timeout
    if DisplayServer.get_name()=="headless": await process_frame
    else: await RenderingServer.frame_post_draw
    if light.get_shader_parameter("phase")<=0. or light.get_shader_parameter("phase")>.24: return fail("Failed to restart")
    pointer(outside,"move")
    await create_timer(1.2).timeout
    if vanes.visible or light.get_shader_parameter("phase")<1: return fail("Key did not settle")
    await drag(at,outside)
    pointer(outside,"left")
    await create_timer(.16).timeout
    if vanes.visible: return fail("Drag out did not cancel")
    click(Vector2(1114,494))
    click(at)
    await create_timer(.22).timeout
    if vanes.visible: return fail("Wound during targeting")
    print("PASS wind, key stroke, shutters, pulse, retrigger, cancel, targeting")
    quit(0)

func inspect_print():
    var start=Vector2(1027,832)
    pointer(start,"move")
    await create_timer(.36).timeout
    var rig=root.find_child("CardStudio",true,false)
    if not rig or not rig.find_child("Setting",true,false) or not rig.find_child("Glass",true,false):
        return fail("Missing 3D preview")
    var frame=rig.find_child("Print*",true,false)
    var ink=root.find_child("Typeset",true,false)
    var labels=ink.find_children("*","Label",true,false).map(func(n): return n.text)
    if not labels.has("眼棱") or not labels.has("0"): return fail("Incorrect cost: "+str(labels))
    var before=frame.rotation.y
    await screenshot("tilt-left")
    for i in 24:
        pointer(start.lerp(Vector2(1123,833),float(i+1)/24),"move")
        await create_timer(.012).timeout
    await create_timer(.21).timeout
    if not is_instance_valid(frame) or absf(before-frame.rotation.y)<.19: return fail("Preview does not track the cursor")
    var print_bounds=rig.get_texture().get_image().get_used_rect()
    if print_bounds.size.x<380 or print_bounds.size.y<530 or not Rect2i(2,2,536,704).encloses(print_bounds):
        return fail("Clipped card: "+str(print_bounds))
    await screenshot("tilt-right")
    for i in 10:
        pointer(Vector2(1067-i*65,834),"move")
        await process_frame
    pointer(Vector2(957,494),"move")
    await create_timer(.42).timeout
    if root.find_children("CardStudio*","SubViewport",true,false).size()!=1: return fail("Multiple preview worlds")
    labels=root.find_child("Typeset",true,false).find_children("*","Label",true,false).map(func(n): return n.text)
    if not labels.has("冰风雪人") or not labels.has("2"): return fail("Preview ignored wounds: "+str(labels))
    await screenshot("unit")
    pointer(Vector2(272,677),"move")
    await create_timer(.16).timeout
    if root.find_child("Inspection",true,false) or root.find_child("Typeset",true,false): return fail("Inspection survived mouse exit")
    print("PASS inspect, responsive depth, full hand, modified cost, wounds, disposal")
    quit(0)

func awards():
    var titles=["胜利","落败","平局"]
    var bows=[38,26,29,33,25,33,24,36,27,34,41]
    for i in 33:
        var faction=1+floori(i/3.)
        var result=i%3
        for j in 200:
            if not root.find_child("Award",true,false) and root.find_child("EndTurn",true,false): break
            await process_frame
        if root.find_child("Award",true,false) or root.find_child("Action0",true,false): return fail("Old result or history survived")
        await create_timer(.08).timeout
        click(Vector2(1468,398))
        for j in 200:
            if root.find_child("Award",true,false): break
            await process_frame
        var award=root.find_child("Award",true,false)
        var button=root.find_child("RepeatPractice",true,false)
        if not award or not button or not button.disabled or not root.find_child("Action0",true,false): return fail("Missing entry animation or history %s"%i)
        var hero=award.find_child("Laureate%d"%faction,true,false)
        var crest=award.find_child("VerdictSeal%d"%faction,true,false)
        if not hero or not crest: return fail("Missing award models %s"%i)
        var face=hero.find_child("Mask",true,false)
        var start=face.transform
        pointer(Vector2(959,665),"move")
        await create_timer(.46).timeout
        if start.is_equal_approx(face.transform): return fail("No pose %s"%i)
        if root.find_child("Inspection",true,false) or root.find_child("ActionDetail",true,false): return fail("Inspection behind award %s"%i)
        var audio=root.find_children("*","AudioStreamPlayer",true,false).filter(func(n):return n.stream!=null).map(func(n):return n.stream.resource_path.get_file())
        var cue=["victory","defeat","draw"][result]
        if not audio.has("sfx_f1_%s.ogg"%cue) or not audio.has("sfx_f1_power_%d.ogg"%faction): return fail("Wrong sound %s"%i)
        await create_timer(.66).timeout
        var pitch=[-11,bows[faction-1],0][result]
        if absf(face.rotation_degrees.x-pitch)>.1 or absf(crest.rotation.x)>.01 or button.disabled: return fail("Wrong final pose %s"%i)
        if not root.find_children("*","Label",true,false).any(func(n):return n.text==titles[result]): return fail("Wrong outcome")
        await screenshot("award-%02d-%s"%[faction,cue])
        if i==32: break
        click(Vector2(955,694))
        if i==0:
            for j in 200:
                if root.find_children("*","Label",true,false).any(func(n):return n.text.begins_with("入场凭证失效")): break
                await process_frame
            if not is_instance_valid(award) or not root.find_children("*","Label",true,false).any(func(n):return n.text.begins_with("入场凭证失效")):
                return fail("Lost result or error after admission failure")
            click(Vector2(955,694))
            click(Vector2(955,694))
    click(Vector2(649,694))
    await create_timer(.45).timeout
    if root.find_child("Award",true,false) or not root.find_child("ConsoleView",true,false): return fail("Home not restored")
    print("PASS awards 33/33, sound, pose, new rooms, failed admission, duplicate click, no stale history")
    quit(0)

func draw_result():
    click(Vector2(1468,398))
    for i in 120:
        if root.find_child("Award",true,false): break
        await process_frame
    var medal=root.find_child("Award",true,false)
    if not medal: return fail("Missing result")
    var gear=medal.find_child("Gear",true,false)
    if absf(gear.rotation_degrees.z)<10: return fail("No incoming movement")
    await create_timer(1.1).timeout
    var mask=medal.find_child("Laureate10",true,false).find_child("Mask",true,false)
    if absf(mask.rotation.x)>.01 or absf(gear.rotation.z)>.01: return fail("Neutral pose not reached")
    if not root.find_children("*","Label",true,false).any(func(n): return n.text=="平局"): return fail("Missing draw label")
    await screenshot("draw")
    for i in 140:
        if not is_instance_valid(medal): break
        await create_timer(.02).timeout
    var awards=root.find_children("Award","SubViewport",true,false)
    if is_instance_valid(medal) or awards.size()!=1 or absf(awards[0].find_child("Gear",true,false).rotation.z)>.01:
        return fail("Reconnected draw played twice")
    await create_timer(.12).timeout
    await screenshot("restored")
    click(Vector2(649,694))
    await create_timer(.45).timeout
    if root.find_child("BattleResult",true,false) or root.find_child("Award",true,false): return fail("Result leaked")
    print("PASS draw, pose, restored without repeating, return home")
    quit(0)

func right(at):
    pointer(at,"move")
    var owner=root.gui_get_hovered_control()
    print("inspect ",at," hit=",owner.get_path() if owner else "none"," mouse=",root.get_mouse_position())
    pointer(at,"right",true)
    pointer(at,"right")
    pointer(Vector2(850,655),"move")
    await create_timer(.32).timeout

func open_print(at, label, change=""):
    await right(at)
    var name_label=root.find_child("PrintName",true,false)
    if not name_label or name_label.text!=label: return fail("Missing print: "+label)
    if not change.is_empty():
        var stat=root.find_child("PrintChanges",true,false)
        if not stat or not stat.text.contains(change): return fail("Missing stat: "+change)
    return true

func transmute(stage,simple):
    var hand=Vector2(638,820)
    var victim=Vector2(643,300)
    if not simple:
        for at in [Vector2(83,202),Vector2(700,78)]:
            await right(at)
            var print_name=root.find_child("PrintName",true,false)
            if root.find_child("Orrery",true,false): return fail("Secret inspection at "+str(at)+": "+(print_name.text if print_name else "unknown"))
        if not await open_print(Vector2(965,667),"引灵"): return
        if root.find_children("Follow*","Button",true,false).size()!=4: return fail("Wrong totem count")
        await screenshot("totems")
        await right(Vector2(455,460))
        if not await open_print(Vector2(644,674),"奥达奇战刃","耐久"): return
        await right(Vector2(455,460))
        if not await open_print(Vector2(957,494),"冰风雪人","生命"): return
        await right(Vector2(455,460))
        if not await open_print(hand,"变形术","费用"): return
        await screenshot("changes")
        await right(Vector2(455,460))
        click(hand)
        await right(victim)
        if root.find_child("Orrery",true,false): return fail("Cancel opened inspection")
    for i in 3:
        var target=Vector2(800,494) if i==1 else victim
        var target_id=14 if i==1 else 23
        await drag(hand+Vector2(73*i,0),target)
        pointer(target,"left")
        pointer(Vector2(361,673),"move")
        var found=false
        for frame in 160:
            await process_frame
            var light=stage.find_child("Transmute"+str(target_id),true,false)
            if simple:
                if light: return fail("High detail in simple mode")
                if not root.find_child("Hand"+str(701+i),true,false): break
                continue
            if not light or light.material_override.get_shader_parameter("phase")<.41: continue
            var old=stage.find_child("Former"+str(target_id),true,false)
            if not old or old.position.distance_to(Vector3((target.x-800)*.01,(450-target.y)*.01,.43))>.01: return fail("Wrong socket")
            found=true
            if i<2: await screenshot("sweep-"+str(i))
            else:
                var e=InputEventKey.new()
                e.keycode=KEY_SPACE
                e.pressed=true
                Input.parse_input_event(e)
                await create_timer(.09).timeout
                if is_instance_valid(light) or is_instance_valid(old): return fail("Skip retained old form")
                e=e.duplicate()
                e.pressed=false
                Input.parse_input_event(e)
            break
        if not found and not simple: return fail("No transition: "+str(i))
        await create_timer(.62).timeout
        if stage.find_child("Former*",true,false) or stage.find_child("Transmute*",true,false): return fail("Leaked transition")
        if stage.find_children("Piece*","Node3D",true,false).size()!=14: return fail("Board count changed")
        if not simple and i==0:
            if not await open_print(Vector2(83,202),"变形术"): return
            await right(Vector2(455,460))
            if not await open_print(victim,"绵羊"): return
            await right(Vector2(455,460))
    click(Vector2(1470,398))
    await create_timer(.71).timeout
    var world=root.find_child("MeridianView",true,false)
    if not world.has_node("Piece9202_14") or not world.has_node("Piece9202_23") or world.find_child("Transmute*",true,false):
        return fail("Wrong final forms")
    var turns=root.find_children("*","Label",true,false).map(func(n):return n.text)
    if not turns.has("第 13 回合"): return fail("No reconnect")
    await screenshot("restored")
    print("PASS ","simple" if simple else "transmute",", friendly and enemy forms, repeated target and restore")
    root.propagate_notification(Node.NOTIFICATION_WM_CLOSE_REQUEST)

func run():
    if DisplayServer.get_name()=="headless": root.notify_mouse_entered()
    if OS.get_environment("BATTLE_TEST")=="simple":
        var config=ConfigFile.new()
        config.set_value("display","simple_fx",true)
        config.save("user://display.cfg")
    root.add_child(load("res://Main.tscn").instantiate())
    for i in 120:
        if root.find_child("MeridianView",true,false) != null: break
        await create_timer(.05).timeout
    await create_timer(.65).timeout
    var stage = root.find_child("MeridianView",true,false)
    if stage:
        # Logical clicks can still succeed when the 3D image is enlarged and cropped.
        var turn = root.find_child("EndTurn",true,false)
        if not turn: return fail("Missing end turn control")
        var hud = turn.get_parent()
        var boards = hud.get_children().filter(func(node): return node is TextureRect and node.texture == stage.get_texture())
        if boards.size() != 1 or not boards[0].is_visible_in_tree(): return fail("Expected one visible battle surface")
        if boards[0].get_rect() != Rect2(Vector2.ZERO,hud.size):
            return fail("Battle viewport %s drawn at %s, HUD size %s" % [stage.size,boards[0].get_rect(),hud.size])
    if stage and OS.get_environment("BATTLE_TEST") in ["transmute","simple"]: return await transmute(stage,OS.get_environment("BATTLE_TEST")=="simple")
    if stage != null and OS.get_environment("BATTLE_TEST") == "awards": return await awards()
    if stage != null and OS.get_environment("BATTLE_TEST") == "rival": return await rival()
    if stage != null and OS.get_environment("BATTLE_TEST") == "powers": return await powers(stage)
    if stage != null and OS.get_environment("BATTLE_TEST") == "mana": return await mana(stage)
    if stage != null and OS.get_environment("BATTLE_TEST") == "spell": return await spell()
    if stage != null and OS.get_environment("BATTLE_TEST") == "reuse": return await reuse()
    if stage != null and OS.get_environment("BATTLE_TEST") == "placement": return await placement(stage)
    if stage != null and OS.get_environment("BATTLE_TEST") == "melee": return await melee(stage)
    if stage != null and OS.get_environment("BATTLE_TEST") == "journal": return await journal(stage)
    if stage == null or stage.find_children("Piece*", "Node3D", true, false).size() != 14:
        return fail("Expected 14 units on the board")
    if stage.find_children("Mask", "MeshInstance3D", true, false).size() != 2:
        return fail("Expected two class models")
    var sculptures={}
    for id in [1000648,1069668,1000090,1069542]:
        var model=stage.find_child("Sculpt"+str(id),true,false)
        var torso=model.find_child("Torso",true,false) if model else null
        var face=model.find_child("Face",true,false) if model else null
        if not torso or not face or not face.has_node("Detail"):
            return fail("Missing sculpted unit: "+str(id))
        var bounds=face.mesh.get_aabb().merge(torso.mesh.get_aabb())
        if bounds.size.z<.4 or bounds.size.x>1.26 or bounds.size.y>1.34: return fail("Unit bounds: "+str(bounds))
        sculptures[face]=[face.transform,id==1000090]
    if OS.get_environment("BATTLE_TEST")=="poses": return await carving_poses(stage)
    var text = root.find_children("*", "Label", true, false).map(func(label): return label.text)
    if text.count("流放") != 2 or not text.has("残骸  7"):
        return fail("Edge cards or class resource mismatch")
    var armor = root.find_children("Armor", "Label", true, false).map(func(label): return label.text)
    if not armor.has("2") or not armor.has("8"): return fail("Armor did not reach both heroes")
    if OS.get_environment("BATTLE_TEST") == "impact": return await impact()
    if OS.get_environment("BATTLE_TEST") == "seal": return await seal(stage)
    if OS.get_environment("BATTLE_TEST") == "clock": return await clock(stage)
    if OS.get_environment("BATTLE_TEST") == "draw": return await draw_result()
    if OS.get_environment("BATTLE_TEST") == "inspect": return await inspect_print()
    if OS.get_environment("BATTLE_TEST") == "wind": return await wind(stage)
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
    for face in sculptures:
        if face.transform.is_equal_approx(sculptures[face][0])!=sculptures[face][1]: return fail("Incorrect idle under ice: "+str(face))
    print("PASS full board, frames=",spans.size()," fps=",1000./spans.reduce(func(a,b): return a+b)*spans.size()," p95_ms=",spans[170])
    quit(0)
