"""Run with UnrealEditor-Cmd -run=pythonscript -script=<this file>.
Bake swings, an overhead slam, a full-body turn, a shield rush and alternating punches on SK_DD_Body.
Set DD_ATTACK_TO_BAKE to a weapon row name (e.g. ToyHammer) to bake only its clip.
"""
import unreal
import json
import math
import os

A = unreal.AnimPoseExtensions
LOCAL = unreal.AnimPoseSpaces.LOCAL
WORLD = unreal.AnimPoseSpaces.WORLD
SOURCES = {
    'Bat': '/Game/Characters/Animations/Combat/AN_DD_Attack_Light',
    'WoodHammer': '/Game/Characters/Animations/Combat/Retargeted/DD_Great_Sword_Slash_Anim',
    'ToyHammer': '/Game/Characters/Animations/Combat/Retargeted/DD_AN_Source_StandingMelee360',
    'Unarmed': '/Game/Characters/Animations/Combat/AN_DD_Unarmed_Held',
}
NAMES = {'Bat':'Light','WoodHammer':'Heavy','ToyHammer':'Spin','Unarmed':'Unarmed','TerrainHammer':'Slam','ChargeShield':'ShieldRush'}
SPIN_CYCLE_SECONDS = 0.40
RUSH_CYCLE_SECONDS = 0.60
IDLE = '/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle'

def add(a,b): return tuple(x+y for x,y in zip(a,b))
def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def mul(a,s): return tuple(x*s for x in a)
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def length(a): return math.sqrt(dot(a,a))
def norm(a): return mul(a,1/max(1e-9,length(a)))
def vec(v): return (v.x,v.y,v.z)
def qtuple(q): return (q.x,q.y,q.z,q.w)
def qmul(a,b):
    av,bv=a[:3],b[:3]
    v=add(add(mul(bv,a[3]),mul(av,b[3])),cross(av,bv))
    return (*v,a[3]*b[3]-dot(av,bv))
def qrot(q,v):
    t=mul(cross(q[:3],v),2)
    return add(v,add(mul(t,q[3]),cross(q[:3],t)))
def qaxis(axis,angle): return (*mul(norm(axis),math.sin(angle/2)),math.cos(angle/2))
def qbetween(a,b):
    a,b=norm(a),norm(b)
    d=max(-1,min(1,dot(a,b)))
    if d < -.99999:
        axis=cross(a,(0,0,1))
        if length(axis)<1e-5: axis=cross(a,(0,1,0))
        return qaxis(axis,math.pi)
    q=(*cross(a,b),1+d)
    return mul(q,1/max(1e-9,length(q)))
def blendq(a,b,w):
    if dot(a,b)<0: b=mul(b,-1)
    q=add(mul(a,1-w),mul(b,w))
    return mul(q,1/max(1e-9,length(q)))
def smooth(x):
    x=max(0,min(1,x))
    return x*x*(3-2*x)
class NumericPose:
    # Own numeric values instead of retaining references into Unreal's temporary pose buffers.
    def __init__(self, native, bones, parents):
        self.parents=parents
        self.local={}
        for name in bones:
            t=A.get_bone_pose(native,name,LOCAL)
            self.local[str(name)]=[vec(t.translation),qtuple(t.rotation),vec(t.scale3d)]
    def world(self,name):
        p,q,scale=self.local[str(name)]
        parent=self.parents.get(str(name))
        if not parent or parent not in self.local: return p,q,scale
        pp,pq,ps=self.world(parent)
        return add(pp,qrot(pq,tuple(x*y for x,y in zip(p,ps)))),qmul(pq,q),tuple(x*y for x,y in zip(scale,ps))
    def rotate_world(self,name,q):
        parent=self.parents.get(name)
        pq=self.world(parent)[1] if parent and parent in self.local else (0,0,0,1)
        iq=(-pq[0],-pq[1],-pq[2],pq[3])
        self.local[name][1]=qmul(iq,q)
    def point(self,name,local):
        p,q,scale=self.world(name)
        return add(p,qrot(q,tuple(x*y for x,y in zip(local,scale))))

# Actor-space blocking for the oversized Guardian gloves. Their vertices follow
# the forearm, not the mannequin's finger/hand tracks. All rotations are local
# to the animated parent after posing; no bone length or character scale changes.
def rot(axis,degrees): return qaxis(axis,math.radians(degrees))
def inv(q): return (-q[0],-q[1],-q[2],q[3])
def mix(a,b,t): return a+(b-a)*t
def radial(yaw,distance,z):
    a=math.radians(yaw)
    return (distance*math.cos(a),distance*math.sin(a),z)

def orient(primary,secondary,direction,up):
    # Resolve the roll explicitly. A frame-by-frame aim with free twist can flip at the wrist.
    d=norm(direction)
    swing=qbetween(primary,d)
    v=qrot(swing,secondary)
    a=norm(sub(v,mul(d,dot(v,d))))
    b=norm(sub(up,mul(d,dot(up,d))))
    roll=math.atan2(dot(d,cross(a,b)),dot(a,b))
    return qmul(qaxis(d,roll),swing)

SIDE_SWINGS=('Bat','WoodHammer')

def grip_rotation(combat,row,pivot,base):
    # Match OnRep_WeaponID, including the final mesh-local handle twist.
    tilt=rot(cross(qrot(base,(0,0,1)),pivot),row['GripTiltDegrees'])
    roll=rot(pivot,row['GripRollDegrees'])
    rotation=qmul(roll,qmul(tilt,base))
    if row['Name'] in SIDE_SWINGS:
        rotation=qmul(rotation,rot((0,0,1),combat.get_editor_property('hammer_grip_twist_degrees')))
    elif row['Name']=='ToyHammer':
        palm=qrot(inv(rotation),pivot)
        if math.hypot(*palm[:2])>1e-4:
            rotation=qmul(rotation,qaxis((0,0,1),math.atan2(-palm[1],-palm[0])))
    return rotation

def level_hammer(tip,head_axis,direction):
    # The head spans the model's X axis. Preserve its angle with the
    # elbow-to-tip vector, but put both striking faces at the same height.
    aim=norm(direction)
    horizontal=(*aim[:2],0)
    along=dot(norm(tip),head_axis)/max(1e-6,length(horizontal))
    assert abs(along)<1., "Hammer target is too steep to keep its head level"
    forward=norm(horizontal)
    across=cross(forward,(0,0,1))
    target=add(mul(forward,along),mul(across,math.sqrt(1-along*along)))
    return orient(tip,head_axis,aim,target)

def support_grip(pose,body,pivot,shaft,palm,terrain,weight):
    # Solve a two-bone chain to the shaft. The Guardian glove follows
    # lowerarm_l, so the palm is the endpoint of the second link.
    if weight<=0: return
    upper,lower='upperarm_l','lowerarm_l'
    shoulder=pose.world(upper)[0]
    elbow=pose.world(lower)[0]
    # Grip about 17 cm above the main hand on each model. The shorter
    # slam handle is scaled to .70 with its right hand at local Z = 7.
    target=pose.point('lowerarm_r',add(pivot,mul(shaft,31 if terrain else 20)))
    reach=sub(target,shoulder)
    direction=norm(reach)
    a,b=length(sub(elbow,shoulder)),length(palm)
    dist=max(abs(a-b)+.1,min(length(reach),a+b-.3))
    along=(a*a-b*b+dist*dist)/(2*dist)
    # Keep the left elbow outside the ribs, below the grip on the side swing.
    pole=qrot(inv(body[1]),(.65,-1,-2.3) if terrain else (0,-.45,-1))
    out=norm(sub(pole,mul(direction,dot(pole,direction))))
    bend=add(mul(direction,along),mul(out,math.sqrt(max(0,a*a-along*along))))
    start_upper,start_lower=pose.local[upper][1],pose.local[lower][1]
    delta=qbetween(sub(elbow,shoulder),bend)
    pose.rotate_world(upper,qmul(delta,pose.world(upper)[1]))
    q=pose.world(lower)[1]
    pose.rotate_world(lower,qmul(qbetween(qrot(q,palm),sub(reach,bend)),q))
    pose.local[upper][1]=blendq(start_upper,pose.local[upper][1],weight)
    pose.local[lower][1]=blendq(start_lower,pose.local[lower][1],weight)

def shape(pose,name,t,row,body,grip,shaft,head_axis=None):
    bp,bq,_=body
    def at(bone): return add(bp,qrot(bq,pose.world(bone)[0]))
    def rotate(bone,delta):
        pose.rotate_world(bone,qmul(inv(bq),qmul(delta,qmul(bq,pose.world(bone)[1]))))
    def arm(side,elbow_dir,goal):
        upper,lower='upperarm_'+side,'lowerarm_'+side
        sign=1 if side=='r' else -1
        # Keep the elbow on a single bend plane; the glove follows a short arc into contact.
        rotate(upper,qbetween(sub(at(lower),at(upper)),elbow_dir))
        if name=='ToyHammer':
            # Keep the radial aim, but let the head rise and fall with the elbow.
            # The mirrored mount reverses the shaft axis while preserving local X.
            tip=mul(add(grip,mul(shaft,57)),sign)
            direction=sub(goal,at(lower))
            q=level_hammer(tip,mul(head_axis,-sign),(*direction[:2],0.))
        elif head_axis is not None and side=='r':
            tip=add(grip,mul(shaft,93 if name=='WoodHammer' else 14))
            q=level_hammer(tip,head_axis,sub(goal,at(lower)))
        else:
            q=orient(mul(grip,sign),mul(shaft,sign),sub(goal,at(lower)),(0,0,1))
        pose.rotate_world(lower,qmul(inv(bq),q))
    def chest(yaw,lean,bank):
        for i,w in enumerate((.12,.19,.23,.24,.22),1):
            delta=qmul(rot((0,0,1),yaw*w),qmul(rot((0,1,0),lean*w),rot((1,0,0),bank*w)))
            rotate('spine_0'+str(i),delta)
        # Look into the strike instead of letting the chin follow the whole torso.
        for bone,w in [('neck_01',.42),('neck_02',.28),('head',.30)]:
            rotate(bone,qmul(rot((0,1,0),-lean*.70*w),rot((0,0,1),-yaw*.68*w)))
    if name=='ChargeShield':
        # The upper-body slot blends into a sustained brace. Keep both ends
        # of the loop raised so the shield never drops between strides.
        phase=2*math.pi*t/RUSH_CYCLE_SECONDS
        stride,bob=math.sin(phase),math.sin(phase*2)
        chest(18+2*stride,24+1.7*bob,3+2*stride)
        # Match the lowerarm_l mount in OnRep_WeaponID. Point the shield's
        # outward (+Y) axis ahead and carry the glove across the chest.
        outward=norm((.042,.593,.804))
        rotate('upperarm_l',qbetween(sub(at('lowerarm_l'),at('upperarm_l')),(1,-.29,-.03+.05*bob)))
        brace=orient(outward,(38.6,-27.8,30.4),(1,-.03+.02*stride,.06+.015*bob),(0,1,-.50+.06*stride))
        pose.rotate_world('lowerarm_l',qmul(inv(bq),brace))
        rotate('upperarm_r',rot((0,1,0),19+7*stride))
        rotate('lowerarm_r',rot((0,1,0),-13+4*math.cos(phase)))
        # Counter the forward lean and leftward turn of the running pelvis
        # that is blended below spine_01 in the locomotion graph.
        rotate('spine_01',qmul(rot((0,0,1),21),rot((0,1,0),-12)))
        return

    if name=='ToyHammer':
        # Pivot the whole character about the pelvis. The montage uses FullBody,
        # leaving the capsule free to travel with held movement input.
        phase=2*math.pi*t/SPIN_CYCLE_SECONDS
        bob=math.sin(phase*2)
        chest(-10,-4+bob,0)
        # Aim the two heads half a turn apart in the horizontal plane.
        for side,sign in [('r',1),('l',-1)]:
            arm(side,(.05*sign,.46*sign,-1),(39*sign,66*sign,0))
            rotate('thigh_'+side,rot((0,1,0),-7-9*sign*math.sin(phase)))
            rotate('calf_'+side,rot((0,1,0),15+10*sign*math.sin(phase)))
            rotate('foot_'+side,rot((0,1,0),-8))
        p=pose.local['pelvis'][0]
        pose.local['pelvis'][0]=(0,0,p[2]-2+1.3*bob)
        rotate('pelvis',qaxis((0,0,1),-phase))
        # IK targets live outside the pelvis hierarchy. Keep them with the
        # soles even when the spin is sampled by another animation graph.
        for side in ('l','r'):
            ik='ik_foot_'+side
            fp,fq,_=pose.world('foot_'+side)
            pp,pq,ps=pose.world(pose.parents[ik])
            pose.local[ik][0]=tuple(v/s for v,s in zip(qrot(inv(pq),sub(fp,pp)),ps))
            pose.rotate_world(ik,fq)
        return

    if name=='TerrainHammer':
        # Keep the hammer in the character's sagittal plane. Distribute the
        # drop between a forward bow and rotation around the elbow.
        u=(t-row['Windup']*.5)/(row['Windup']*.5)
        # Gather both hands in front before raising the shaft to vertical.
        contact=.40*smooth(-u/.75) if u<0 else smooth(u**1.25)
        lead=math.sin(math.pi*contact)
        chest(12-4*contact,-3+52*contact**2.6,-2*contact)
        rotate('clavicle_l',qmul(rot((1,0,0),-12*(1-contact)),rot((0,0,1),24+18*contact)))
        rotate('clavicle_r',rot((0,0,1),-15-17*contact))
        # The mesh's +Z is the shaft. Align its +Y with character left so
        # both the handle and striking faces stay in the forward plane.
        angle=math.radians(mix(90,-39,contact))
        q=orient(shaft,(-.04,-.38,-.93),(math.cos(angle),0,math.sin(angle)),(0,-1,0))
        shoulder=at('upperarm_r')
        upper=sub(at('lowerarm_r'),shoulder)
        side=-qrot(q,grip)[1]-shoulder[1]
        swing=math.radians(mix(78,37,contact)-(39+42*contact)*lead)
        below=(math.sin(swing),0,-math.cos(swing))
        assert abs(side)<length(upper), "Hammer centerline is out of reach"
        elbow=add(mul(below,math.sqrt(dot(upper,upper)-side*side)),(0,side,0))
        rotate('upperarm_r',qbetween(upper,elbow))
        pose.rotate_world('lowerarm_r',qmul(inv(bq),q))
        return

    if name=='Unarmed':
        beat=t/row['AttackInterval']
        def punch(u):
            # One wind-up, extension and return per beat; the other arm stays tucked.
            return smooth((u-.015)/.34)*(1-smooth((u-.40)/.53))
        right,left=punch(beat%2),punch((beat+1)%2)
        chest(-24*(right-left),6+7*(right+left),3*(right-left))
        for side,sign,a in [('r',1,right),('l',-1,left)]:
            u=(beat+(0 if side=='r' else 1))%2
            cross_body=smooth((u-.15)/.43)
            y=mix(42,26-44*cross_body,a)*sign
            elbow=add(mul((-.5,sign*.72,-1),1-a),mul((1,sign*.32,-.30),a))
            arm(side,elbow,(mix(37,90,a),y,34+12*a))
        return

    wind,active,rest=row['Windup'],row['ActiveTime'],row['Recovery']
    u=(t-wind)/active
    # Anticipation, a fast middle, then follow-through. Begin moving before
    # the hit window and decelerate after it; preserve the outside edges.
    sweep=smooth((u+.22)/1.44)
    load=smooth(t/(wind*.83))
    release=smooth((t-wind-active-rest*.12)/(rest*.88))
    reach=load*(1-release)
    if name=='WoodHammer':
        # Turn the shoulders with the horizontal sweep, but keep the twist small
        # enough that the ribs and shoulders of the body mesh do not smear.
        angle=76*(1-2*sweep)
        chest(angle*.55+7,22,0)
        rotate('clavicle_l',rot((0,0,1),25))
        rotate('clavicle_r',rot((0,0,1),-12))
        # Tuck the right elbow forward on the wind-up so the support hand still
        # reaches the shaft without the extra torso twist.
        elbow_yaw=angle-30+20*sweep-42*(1-sweep)
        arm('r',radial(elbow_yaw,1,-.46),radial(angle,169,49-20*sweep))
        return
    chest(mix(5,-36,smooth((u+.46)/1.60))*reach,(15+4*math.sin(math.pi*sweep))*reach,(5-10*sweep)*reach)
    angle=63*(1-2*sweep)
    lift=49-21*sweep
    goal=radial(angle,123,lift)
    shoulder=at('upperarm_r')
    ahead=radial(angle-8,130,lift-9)
    elbow=norm(sub(ahead,shoulder))
    arm('r',elbow,goal)
    # A small counter-swing keeps the free glove out of the hammer's path.
    rotate('upperarm_l',rot((0,1,0),-20+37*sweep))
    rotate('lowerarm_l',rot((0,1,0),-24+8*sweep))

def author():
    cls=unreal.load_class(None,'/Game/Characters/Blueprint/BP_DontDropCharacter.BP_DontDropCharacter_C')
    cdo=unreal.get_default_object(cls)
    body=cdo.get_component_by_class(unreal.SkeletalMeshComponent)
    combat=cdo.get_component_by_class(unreal.CombatComponent)
    table=combat.get_editor_property('weapon_table')
    original=json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
    rows=json.loads(json.dumps(original))
    bodytf=(vec(body.relative_location),qtuple(body.relative_rotation.quaternion()),vec(body.relative_scale3d))
    options=unreal.AnimPoseEvaluationOptions()
    options.evaluation_type=unreal.AnimDataEvalType.RAW
    options.optional_skeletal_mesh=body.skeletal_mesh_asset
    idle=unreal.load_asset(IDLE)
    native=A.get_anim_pose_at_time(idle,0.,options)
    bones=list(A.get_bone_names(native))
    parents={str(b):str(body.get_parent_bone(b)) for b in bones}
    grips=combat.get_editor_property('weapon_grip_offsets')
    left_palm=mul(vec(combat.get_editor_property('right_glove_center')),-1)
    selected=os.getenv('DD_ATTACK_TO_BAKE')
    if selected and (selected not in NAMES or not any(row['Name']==selected for row in rows)):
        raise ValueError('Unknown DD_ATTACK_TO_BAKE row: '+selected)
    for row in rows:
        name=row['Name']
        if name not in NAMES or (selected and name!=selected): continue
        rush=name=='ChargeShield'
        held=rush or name in ('Unarmed','ToyHammer')
        terrain=name=='TerrainHammer'
        head_axis=None
        if rush:
            pivot=shaft=None
        elif terrain:
            # Match the default head scale, handle socket and palm anchor in OnRep_WeaponID.
            shaft=mul(norm((.02,.93,-.38)),.70)
            pivot=sub((-38.6,27.8,-30.4),mul(shaft,7))
        else:
            row['bConstrainMeshHitsToAttackBounds']=True
            row['bAlternatingPunches']=name=='Unarmed'
            row['WeaponMeshScale'],row['GripTiltDegrees'],row['GripRollDegrees'],row['HammerHeadFraction']={
                'Bat':(2.25,34.,-68.,.34),'WoodHammer':(1.,26.,-65.,.34),
                'ToyHammer':(.76,0.,-58.,.38),'Unarmed':(1.,0.,0.,0.)
            }[name]
            grip=grips[name if name!='Unarmed' else 'Bat']
            pivot=vec(grip.translation)
            rotation=grip_rotation(combat,row,pivot,qtuple(grip.rotation))
            shaft=qrot(rotation,(0,0,row['WeaponMeshScale']))
            if name in SIDE_SWINGS or name=='ToyHammer': head_axis=qrot(rotation,(1,0,0))
            if name=='Unarmed': pivot=vec(combat.get_editor_property('right_glove_center'))
        dest='/Game/Characters/Animations/Combat/LegacyArc/AN_DD_LegacyArc_'+NAMES[name]
        source=SOURCES['ToyHammer'] if terrain or rush else SOURCES[name]
        animation=unreal.load_asset(dest) if unreal.EditorAssetLibrary.does_asset_exist(dest) else unreal.EditorAssetLibrary.duplicate_asset(source,dest)
        rate=animation.get_editor_property('data_model_interface').get_frame_rate()
        fps=rate.numerator/rate.denominator
        if rush: duration=RUSH_CYCLE_SECONDS
        elif name=='ToyHammer': duration=SPIN_CYCLE_SECONDS
        elif name=='Unarmed': duration=2*row['AttackInterval']
        else: duration=row['Windup']+row['ActiveTime']+row['Recovery']
        count=round(fps*duration)
        keys={str(b):[[],[],[]] for b in bones}
        for frame in range(count+1):
            t=frame/fps
            pose=NumericPose(native,bones,parents)
            original_q={k:v[1] for k,v in pose.local.items()}
            shape(pose,name,t,row,bodytf,pivot,shaft,head_axis)
            w=1.
            if not held:
                if terrain:
                    # Keep the head planted for two frames. Use a single return
                    # arc, slowing the middle where forearm rotation travels furthest.
                    pause=.2*row['ActiveTime']
                    pull=smooth((t-row['Windup']-pause)/max(.001,row['Recovery']+pause))
                    pull+=.036*math.sin(2*math.pi*pull)
                    w=smooth(t/(row['Windup']*.36))*(1-pull)
                else:
                    w=smooth(t/(row['Windup']*.84))*(1-smooth((t-row['Windup']-row['ActiveTime']-row['Recovery']*.14)/(row['Recovery']*.78)))
                # Blend both arms toward the overhead pose together. Chasing the
                # moving grip before it is reachable twists the shoulder on lift.
                raising=terrain and t<row['Windup']*.5
                if raising:
                    support_grip(pose,bodytf,pivot,shaft,left_palm,True,1.)
                for bone,values in pose.local.items():
                    values[1]=blendq(original_q[bone],values[1],w)
                # Carry the glove back in FRONT of the torso. Independent shortest-path
                # blending otherwise pulls it through the stomach and the hammer into the floor.
                if terrain and t>row['Windup']:
                    # Raise along the swing plane, then let the arm settle at the hip.
                    lift_axis=radial(-90+130*(1-w),1,0)
                    lift=rot(qrot(inv(bodytf[1]),lift_axis),24*math.sin(math.pi*w)*w**.75)
                    pose.rotate_world('upperarm_r',qmul(lift,pose.world('upperarm_r')[1]))
                elif not terrain and t>row['Windup']+row['ActiveTime']:
                    raise_arm=-26*math.sin(math.pi*w)
                    lift=rot(qrot(inv(bodytf[1]),(0,1,0)),raise_arm)
                    pose.rotate_world('upperarm_r',qmul(lift,pose.world('upperarm_r')[1]))
                # Follow the final right-arm pose until the support hand releases.
                if not raising and (terrain or name=='WoodHammer'):
                    support_grip(pose,bodytf,pivot,shaft,left_palm,terrain,smooth(w/.87))
            for bone,(p,q,s) in pose.local.items():
                tr,qr,sc=keys[bone]
                if qr and dot(qtuple(qr[-1]),q)<0: q=mul(q,-1)
                tr.append(unreal.Vector(*p))
                qr.append(unreal.Quat(*q))
                sc.append(unreal.Vector(*s))
        if held:
            for bone,(p,q,s) in keys.items():
                assert abs(dot(qtuple(q[-1]),qtuple(q[0])))>.99998, bone
                assert length(sub(vec(p[-1]),vec(p[0])))<.01, bone
        controller=animation.get_editor_property('controller')
        controller.open_bracket('Bake Guardian attack poses',False)
        try:
            controller.remove_all_bone_tracks(False)
            controller.set_number_of_frames(unreal.FrameNumber(count),False)
            for bone,(p,q,s) in keys.items():
                assert controller.add_bone_curve(bone,False)
                assert controller.set_bone_track_keys(bone,p,q,s,False)
        finally:
            controller.close_bracket(False)
        animation.set_editor_property('enable_root_motion',False)
        animation.set_editor_property('force_root_lock',True)
        animation.set_editor_property('root_motion_root_lock',unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
        assert unreal.EditorAssetLibrary.save_loaded_asset(animation)
        row['AttackAnimation']="/Script/Engine.AnimSequence'"+dest+'.'+dest.split('/')[-1]+"'"
        unreal.log('BAKED_MELEE '+name+' '+str(count)+' frames')
    if rows!=original:
        assert unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table,json.dumps(rows))
        assert unreal.EditorAssetLibrary.save_loaded_asset(table)

author()
