"""Measure saved attack clips against the old center-sector target grid."""
import unreal,json,math,os,zlib,struct
from pathlib import Path
exec(Path(__file__).with_name('author_legacy_arc_attacks.py').read_text(encoding='utf-8-sig').split('def author():')[0])

def compose(a,b):
    p,q,s=a;bp,bq,bs=b
    return add(p,qrot(q,tuple(x*y for x,y in zip(bp,s)))),qmul(q,bq),tuple(x*y for x,y in zip(s,bs))
def native_tf(t):return vec(t.translation),qtuple(t.rotation),vec(t.scale3d)
def capsule_box_distance(shape,point,half,radius):
    origin,rotation,extent=shape
    iq=(-rotation[0],-rotation[1],-rotation[2],rotation[3])
    lo=qrot(iq,sub(add(point,(0,0,-half+radius)),origin))
    hi=qrot(iq,sub(add(point,(0,0,half-radius)),origin))
    def f(t):
        v=add(lo,mul(sub(hi,lo),t))
        return sum(max(0,abs(x)-e)**2 for x,e in zip(v,extent))
    a,b=0.,1.
    for _ in range(18):
        c,d=(2*a+b)/3,(a+2*b)/3
        if f(c)<f(d):b=d
        else:a=c
    return f((a+b)/2)<=radius*radius

root=unreal.Paths.project_dir()
cls=unreal.load_class(None,'/Game/Characters/Blueprint/BP_DontDropCharacter.BP_DontDropCharacter_C')
cdo=unreal.get_default_object(cls)
body=cdo.get_component_by_class(unreal.SkeletalMeshComponent)
combat=cdo.get_component_by_class(unreal.CombatComponent)
capsule=cdo.get_component_by_class(unreal.CapsuleComponent)
radius=capsule.get_scaled_capsule_radius();half=capsule.get_scaled_capsule_half_height()
bodytf=(vec(body.relative_location),qtuple(body.relative_rotation.quaternion()),vec(body.relative_scale3d))
rows=json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(combat.get_editor_property('weapon_table')))
options=unreal.AnimPoseEvaluationOptions();options.optional_skeletal_mesh=body.skeletal_mesh_asset;options.evaluation_type=unreal.AnimDataEvalType.COMPRESSED
idle=A.get_anim_pose_at_time(unreal.load_asset(IDLE),0.,options)
report=[];charts=[]
for row in rows:
    name=row['Name']
    if name not in SOURCES:continue
    animation=unreal.load_asset(row['AttackAnimation'])
    assert animation and not animation.get_editor_property('enable_root_motion') and animation.get_editor_property('force_root_lock')
    held=name in ['ToyHammer','Unarmed']
    start=0 if held else row['Windup']
    end=animation.get_play_length() if held else row['Windup']+row['ActiveTime']
    shapes=[];tips=[]
    for sample in range(61):
        time=start+(end-start)*sample/60
        if name=='Unarmed':
            beat=sample//31
            time=beat*row['AttackInterval']+row['Windup']+row['ActiveTime']*(sample%31)/30
        p=A.get_anim_pose_at_time(animation,time,options)
        bones=A.get_bone_names(p);parents={str(n):str(body.get_parent_bone(n)) for n in bones}
        pose=NumericPose(p,bones,parents)
        # Only the spin uses FullBody. All other attacks start at spine_01 in the ABP.
        if name!='ToyHammer':
            for b in ('root','pelvis'):pose.local[b]=native_tf(A.get_bone_pose(idle,b,LOCAL))
        if name=='Unarmed':
            assert row['bAlternatingPunches']
            side='r' if beat==0 else 'l'
            glove=vec(combat.get_editor_property('right_glove_center'))
            offset=glove if beat==0 else mul(glove,-1)
            point=compose(bodytf,(pose.point('lowerarm_'+side,offset),(0,0,0,1),(1,1,1)))[0]
            shapes.append(('sphere',point,combat.get_editor_property('unarmed_hit_radius')));tips.append(point)
        else:
            wm=combat.get_editor_property('weapon_meshes')[name];bounds=wm.get_bounding_box()
            grip=combat.get_editor_property('weapon_grip_offsets')[name]
            gp,gq,gs=native_tf(grip)
            rotation=grip_rotation(combat,row,gp,gq)
            scale=mul(gs,row['WeaponMeshScale'])
            tf=compose(compose(bodytf,pose.world('lowerarm_r')),(gp,rotation,scale))
            mounts=[tf]
            if name=='ToyHammer':
                left=(mul(gp,-1),qmul(rotation,rot((1,0,0),180)),scale)
                mounts.append(compose(compose(bodytf,pose.world('lowerarm_l')),left))
                for hand,mount in enumerate(mounts):
                    for axis in ((1,0,0),(0,0,1)):
                        tilt=abs(qrot(mount[1],axis)[2])
                        assert tilt<.05, ('Spin hammer not level',hand,axis,time,tilt)
            if name in SIDE_SWINGS:
                vertical=abs(qrot(tf[1],(1,0,0))[2])
                assert vertical<.1, (name,'head not level',time,vertical)
            center=tuple((x+y)/2 for x,y in zip(vec(bounds.min),vec(bounds.max)))
            half_size=mul(sub(vec(bounds.max),vec(bounds.min)),.5)
            head=row['HammerHeadFraction']
            split=bounds.max.z-2*half_size[2]*head
            shaft=min(half_size[:2])*.36
            boxes=[((*center[:2],(split+bounds.max.z)*.5),(*half_size[:2],half_size[2]*head)),
                   ((0,0,(bounds.min.z+split)*.5),(shaft,shaft,half_size[2]*(1-head)))]
            for hand,mount in enumerate(mounts):
                for index,(offset,box) in enumerate(boxes):
                    ext=tuple(x*abs(sc)+combat.get_editor_property('mesh_hit_padding') for x,sc in zip(box,mount[2]))
                    point=add(mount[0],qrot(mount[1],tuple(x*y for x,y in zip(offset,mount[2]))))
                    shapes.append(('box',(point,mount[1],ext)))
                    if index==0 and hand==0:tips.append(point)
                    if index==0 and hand==1:
                        assert dot(norm(point[:2]),norm(tips[-1][:2]))<-.95, ('Spin heads misaligned',time)
    points=[];expected=matched=extra=missed=0
    outside_contacts=0;misses=[]
    for r in [70,75,90,110,130,150,170,190,200,220]:
        for angle in range(-180,180,15):
            point=(r*math.cos(math.radians(angle)),r*math.sin(math.radians(angle)),0)
            old=r<=row['Range'] and (name=='ToyHammer' or abs(angle)<=row['AttackArcDegrees']/2)
            hit=False
            for shape in shapes:
                if shape[0]=='sphere':
                    d=sub(point,shape[1]);z=max(0,abs(d[2])-(half-radius));hit=d[0]*d[0]+d[1]*d[1]+z*z<=(radius+shape[2])**2
                else:hit=capsule_box_distance(shape[1],point,half,radius)
                if hit:break
            # Mirror the optional center bounds used after actual mesh contact on the server.
            if hit and not old:outside_contacts+=1
            if row.get('bConstrainMeshHitsToAttackBounds',False): hit=hit and old
            if old:expected+=1
            if old and hit:matched+=1
            if old and not hit:missed+=1;misses.append([r,angle])
            if hit and not old:extra+=1
            points.append((point[0],point[1],(55,210,120) if old and hit else (240,70,70) if old else (245,180,50) if hit else (45,55,70)))
    entry=dict(weapon=name,expected_probe_count=expected,matched=matched,missed=missed,misses=misses,clipped_contacts=outside_contacts,extra=extra,coverage=matched/max(1,expected),animation_length=animation.get_play_length(),capsule_radius=radius)
    report.append(entry);charts.append((row,tips,points));unreal.log('LEGACY_COVERAGE '+json.dumps(entry))

# Diagnostic top-down plot, saved only under Saved/.
w,h=1000,1000;pixels=bytearray([18,24,34]*(w*h))
def pixel(x,y,c):
    x,y=int(x),int(y)
    if 0<=x<w and 0<=y<h:pixels[(y*w+x)*3:(y*w+x)*3+3]=bytes(c)
def dot_image(x,y,c,size=2):
    for a in range(-size,size+1):
        for b in range(-size,size+1):pixel(x+a,y+b,c)
def line(a,b,c):
    steps=max(1,int(max(abs(a[0]-b[0]),abs(a[1]-b[1]))))
    for i in range(steps+1):pixel(a[0]+(b[0]-a[0])*i/steps,a[1]+(b[1]-a[1])*i/steps,c)
for i,(row,tips,points) in enumerate(charts):
    ox,oy=(i%2)*500+250,(i//2)*500+250
    project=lambda p:(ox+p[1],oy-p[0])
    line((ox-235,oy),(ox+235,oy),(70,80,95));line((ox,oy-235),(ox,oy+235),(70,80,95))
    dot_image(ox,oy,(235,235,235),4)
    for x,y,c in points:dot_image(*project((x,y)),c)
    for a,b in zip(tips,tips[1:]):line(project(a),project(b),(80,150,255))
raw=b''.join(b'\0'+pixels[y*w*3:(y+1)*w*3] for y in range(h))
def chunk(k,d):return struct.pack('!I',len(d))+k+d+struct.pack('!I',zlib.crc32(k+d)&0xffffffff)
with open(os.path.join(root,'Saved','LegacyArcCoverage.png'),'wb') as f:f.write(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('!2I5B',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))
with open(os.path.join(root,'Saved','LegacyArcCoverageReport.json'),'w') as f:json.dump(report,f,indent=2)

assert all(r['missed']==0 and r['extra']==0 for r in report), 'Coverage/bounds regression'
