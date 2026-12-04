# Tripo 캐릭터 에셋 파이프라인

Tripo API로 캐릭터 부위를 생성하고, `SK_Mannequin` 스켈레톤에 붙여 게임에 연결하는 절차예요.

- **몸, 모자, 얼굴**: 지금 스타일 유지 (스크린샷 → multiview/image)
- **방어구**: 새 디자인 2세트(A/B) × 투구, 가슴+양팔, 다리 (텍스트 프롬프트)

## 0. 꼭 지켜야 하는 규칙

| 규칙 | 이유 (코드) |
|---|---|
| 모든 부위의 스켈레톤은 **`/Game/Characters/Mannequins/Meshes/SK_Mannequin` 그 자체**여야 해요 (복사본 X) | `ADontDropCharacter::ApplyAppearanceSelections`가 몸과 스켈레톤이 다른 조각을 버려요 |
| Tripo의 자체 리그(animate_rig)는 쓰지 않아요 | 위와 같은 이유. 스키닝은 언리얼에서 다시 해요 |
| 방어구 색이 바뀌어야 하는 슬롯은 `ArmorTint`(Vector) 파라미터가 있는 머티리얼을 써요 | `RefreshArmorColor`가 이 파라미터에 방어구별 색을 넣어요 |
| 원본 GLB와 스크린샷은 레포에 넣지 않아요 | `tools/tripo/input/`, `tools/tripo/out/`은 `.gitignore`에 있어요 |

## 1. API 키 설정 (한 번만)

Tripo 콘솔(developers.tripo3d.ai → API Keys)에서 키를 만들고, **직접** 사용자 환경변수로 등록해요. 키를 파일이나 채팅에 붙이지 마세요.

```powershell
[Environment]::SetEnvironmentVariable("TRIPO_API_KEY", "<콘솔에서 복사한 키>", "User")
```

설정한 뒤에는 새 터미널을 열어야 적용돼요.

## 2. 입력 스크린샷 (몸, 모자, 얼굴)

1. Skeletal Mesh 에디터에서 대상 메시(`SK_DD_Body`, `SK_DD_Crown_Finished`, `SK_DD_Fedora_Finished`, `SK_DD_Face_Neutral`)를 열어요.
2. 레퍼런스 포즈 그대로 두고, 뷰포트를 **Orthographic Front / Left / Back**으로 바꿔요. Lit 모드로 두고, 배경은 단색으로 해요. 그리드는 끄세요.
3. 대상이 화면을 가득 채우게 맞춘 뒤 `HighResShot 2`나 스크린샷으로 저장해요.
4. 다음 경로에 저장해요 (`parts.json`의 경로와 같아야 해요).
   - `tools/tripo/input/body/front.png`, `left.png`, `back.png`
   - `tools/tripo/input/crown/…`, `tools/tripo/input/fedora/…`
   - `tools/tripo/input/face_neutral/front.png`

방어구 A/B는 텍스트 프롬프트로 만들어서 스크린샷이 필요 없어요. 컨셉 이미지가 있으면 `parts.json`에서 그 부위를 `"mode": "image", "image": "input/<part>/front.png"`로 바꾸면 돼요.

## 3. 생성

```powershell
node tools/tripo/tripo_generate.mjs --list
```
```powershell
node tools/tripo/tripo_generate.mjs --part armorA_helmet --dry-run
```
```powershell
node tools/tripo/tripo_generate.mjs --part armorA_helmet --variants 2
```

- `--dry-run`은 보낼 요청만 출력해요. 크레딧이 들지 않아요.
- `--variants 2`는 시드를 바꿔 시안 2개를 만들어요. 결과는 `tools/tripo/out/<part>/v1`, `v2`에 저장돼요(`*.glb`, `preview.*`, `task.json`).
- 중간에 끊겼거나 다시 받아야 하면 `--resume`을 써요. 기록된 작업만 다시 확인해서, 크레딧이 다시 들지 않아요. 결과 파일은 Tripo에 **7일**만 보관돼요.
- 프롬프트, 폴리곤 상한(`face_limit`), 품질은 `tools/tripo/parts.json`에서 바꿔요.
  - `smart_low_poly`를 켜면 `face_limit`은 500~20,000 범위여야 해요.
  - 모델 버전은 `defaults.model` (현재 `v3.1-20260211`)이에요.
- 비용은 작업당 대략 0.1~0.3달러예요. 결과의 `task.json`에 있는 `credits_consumed`로 확인해요.

**권장 순서**: `armorA_helmet` 하나를 4~6단계까지 끝까지 해 보고, 문제가 없으면 나머지를 진행해요.

## 4. 언리얼로 가져오기와 SK_Mannequin 스키닝

1. **임포트**: `out/<part>/vN/<part>.glb`를 `/Game/Characters/Meshes/Tripo/`로 드래그해요.
   - Static Mesh로 가져와요. **Nanite는 꺼요** (Convert 기능은 Nanite 메시를 지원하지 않아요).
   - 이름은 `SM_DDT_<Part>`로 해요.
2. **위치 맞추기**: 레벨에 `SK_DD_Body`(마네킹 A포즈)와 새 메시를 같이 놓고, 새 메시의 위치/회전/스케일을 몸에 맞춰요.
   - Tripo 결과는 미터 단위가 아니고 정면 방향도 다를 수 있어요.
   - 맞춘 값을 메시에 적용해요. Modeling Mode의 `XForm > Edit Pivot` / `Bake Transform`을 쓰면 돼요.
   - 기존 `SK_DD_Guardian_*Armor`를 겹쳐 놓고 비교하면 쉬워요.
3. **스켈레탈 메시로 변환**: 콘텐츠 브라우저에서 스태틱 메시를 우클릭하고 **Convert to Skeletal Mesh**를 골라요. 스켈레톤은 **`SK_Mannequin`**을 지정하고, 이름은 `SK_DDT_<Part>`로 해요.
4. **웨이트 옮기기**: 새 스켈레탈 메시를 열고 **Editing Tools → Skin Weights**에서 **Transfer Weights**를 써요.
   - 소스는 몸이면 `SK_DD_Body`, 방어구면 같은 부위의 `SK_DD_Guardian_*Armor`(없으면 `SK_DD_Body`)예요.
   - 팔꿈치, 무릎, 목처럼 휘는 부분은 Relax / Smooth로 다듬어요.
5. **확인**: 애니메이션 미리보기에서 `MM_Idle`, `BS_Idle_Walk_Run`, `AN_DD_Attack_Light`, `AN_DD_Block_Loop`를 틀어 보고, 찢어지거나 몸을 뚫는 곳이 없는지 봐요.

Transfer Weights 결과가 많이 나쁘면, Blender에서 기존 FBX와 함께 Data Transfer(Vertex Groups)로 웨이트를 옮긴 다음, FBX로 임포트하면서 Skeleton을 `SK_Mannequin`으로 지정하는 방법을 써요.

## 5. 머티리얼과 방어구 색

### 5-1. 방어구 색 데이터 (코드 변경 반영 후 필수)
방어구 색은 이제 코드가 아니라 **`Content/CombatData/DT_Armors`** 행의 `Appearance` 항목에서 정해요.

| 항목 | 의미 |
|---|---|
| `ShellMaterial` | 기존 방어구의 `M_DD_Shell` 슬롯을 통째로 바꿀 머티리얼. 비우면 원래 머티리얼을 써요 |
| `bApplyShellTint` / `ShellTint` | `ArmorTint` 파라미터가 있는 머티리얼(새 Tripo 방어구)에 입힐 색 |

`Content/CombatData/Armor.csv`에는 이미 기존 색과 똑같은 값이 들어 있어요.
- Light: `ShellMaterial = M_DD_Equipment_Silver`
- Heavy: `ShellMaterial = M_DD_Equipment_Dark`
- Medium / Unarmored: 비어 있음 (원래 머티리얼)

에디터에서 `DT_Armors`를 우클릭하고 **Reimport**하면 이 값이 들어가요. 값을 바꿀 때도 CSV를 고친 뒤 다시 임포트하세요. 데이터 테이블에서만 고치면, 다음에 CSV를 임포트할 때 덮어써져요.

새 방어구도 같은 방식으로 정해요. 예: Light는 `bApplyShellTint` 켜고 밝은 은색, Heavy는 켜고 어두운 철색.

> ⚠ `FDDArmorRow` 구조가 바뀌었으니, **새로 빌드한 에디터로** `DT_Armors`를 다시 임포트하세요. 임포트하기 전에는 Light/Heavy도 원래 머티리얼 색으로 보여요.

### 5-2. Tripo 방어구 머티리얼
1. 마스터 머티리얼 `M_DD_TripoArmor`를 만들어요.
   - BaseColor 텍스처 × `ArmorTint`(Vector Parameter, 기본값 흰색)
   - Normal, Metallic/Roughness 텍스처 파라미터
2. 부위마다 머티리얼 인스턴스를 만들어 Tripo 텍스처를 넣고, 방어구 메시의 슬롯에 지정해요.
3. 텍스처 전체가 아니라 일부(금속 판)만 물들이고 싶으면, 마스크(예: Tripo 베이스컬러의 채도나 별도 마스크)로 `lerp`해요.

몸, 얼굴, 모자는 Tripo가 만든 머티리얼/텍스처를 그대로 쓰거나, 기존 `M_DD_*`에 맞춰 바꿔요.

## 6. 게임에 연결

1. `BP_DontDropCharacter`의 Mesh → `SK_DDT_Body` (몸을 진행한 다음에)
2. `DT_DD_CharacterAppearance`
   - **Helmet** `MeshParts` = `[ArmorA_Helmet, ArmorB_Helmet, Crown, Fedora]`
   - **Chest** = `[ArmorA_Chest, ArmorB_Chest]`, `AdditionalMeshes`는 비워요 (가슴+양팔이 한 메시)
   - **Legs** = `[ArmorA_Legs, ArmorB_Legs]`
   - **Face**는 얼굴을 진행한 다음에 바꿔요.
3. 기존 Guardian 에셋은 지우지 말고 후보에서만 빼요. 되돌릴 때 다시 넣으면 돼요.
4. 망치를 쥐는 위치(`CombatComponent`의 `WeaponGripOffsets`, 소켓 `HandGrip_R`)가 손 모양과 맞는지 확인해요.

## 7. 확인 목록

- [ ] 로비에서 방어구 A/B와 모자 후보를 바꿀 수 있어요 (투구 미리보기 위젯 포함)
- [ ] Idle/Run/Jump/공격/블록에서 뚫림이나 늘어짐이 없어요
- [ ] Light/Heavy/Medium 방어구 색이 `DT_Armors` 값대로 보이고, 방어구를 바꾸면 이전 색이 남지 않아요
- [ ] 부위가 깨질 때 그 메시만 사라져요
- [ ] 2인 리슨 서버에서 클라이언트에도 같은 외형과 색이 보여요
- [ ] `stat unit`과 삼각형 수가 기존과 비슷해요
