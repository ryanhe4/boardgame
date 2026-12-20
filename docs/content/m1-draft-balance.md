# M1 초안 밸런스 (#15)

에이전트가 만든 **초안**이다. 사람이 플레이테스트(#16)로 조정한다. 에셋은 `Content/Data/` 아래에 있고, 이 표와 에셋이 다르면 에셋이 맞다. 다만 2026-12-04에 버건디의 성 타일 역할을 반영해 다시 쓴 시대별 표와 Black Market 표(ADR-0010)는 #169가 에셋에 반영하기 전까지는 표가 앞서 있다.

## 경제 규칙 (버건디의 성 방식, `Source/DynastyOfEras/Public/Rules/DoEEconomy.h`)

- **시작 자원**: Gold 1, 상품 3개(Food·Materials·Luxuries 중 무작위), Population은 플레이 순서대로 1/2/3/4.
- **Production**: 놓인 Development만 매 Era 끝에 생산한다. 마지막 Era 생산 중 Gold만 게임 종료 점수(남은 Gold 3개당 1 VP)에 들어간다. 남은 재화(Food·Materials·Luxuries)는 점수가 없다(#157).
- **Build Effect**: 타일을 Build할 때 한 번 받는 것. 자원, **Free Action**, 또는 대상이 제한된 Acquire·Build·Sell이다(ADR-0010).
  - Free Action은 Action Die 없이 고른 값(1–6)으로 하는 Acquire·Build·Trade·Grow 하나이다(#55). Capital을 뺀 Settlement만 준다.
  - 특수 Acquire: 아무 Market Sector에서나, 정해진 분류나 Trait의 타일 하나를 가져온다. Bonus Lap에서는 사라진다.
  - 특수 Build: Holding Area 타일 하나를 Tile Value ±1 조건 없이 짓는다. Tile Value는 Player가 고른다.
  - 특수 Sell: Ware 한 종류를 숫자와 상관없이 판다.
- **Passive**: 놓인 순간부터 계속 적용되는 것(#56, ADR-0005). 같은 타일 종류는 몇 장이든 한 번만 적용되고, 점수는 게임 끝에만 준다. 표기는 다음과 같다.
  - 보정: "X 시 ±1"은 그 행동에서 Action Die를 공짜로 ±1 한다(선택, 6↔1 순환, Population 보정과 함께 쓸 수 있음).
  - 보너스: "X 시 +…"는 그 행동을 할 때 더 받는다.
  - Era 끝: "Era 끝 …당 +…"는 Production 때 더 받는다.
  - 게임 끝: "게임 끝 …당 N VP" 또는 "게임 끝 N VP"(조건 없음, Wonder).
- **배정 기준**:
  - Building은 Era마다 5종이다. 즉시형(Build Effect)과 패시브형(Passive)을 섞는다.
  - 즉시형 Building은 Culture를, 패시브형 Building은 Science를 갖는다. 이 원칙은 새 타일과 효과가 바뀐 타일에만 적용하고, 다른 기존 타일의 값은 그대로 둔다.
  - 한 City Ring에는 같은 종류의 Building을 하나만 지을 수 있다.
  - Passive가 있는 생산 Development는 Era마다 1종이다.
- **즉시형 Building 역할**: Era마다 이름만 바꿔 다시 나온다.

  | 역할 | Build Effect |
  |---|---|
  | 건설자 | 특수 Build |
  | 공방형 | 특수 Acquire: Building |
  | 개척형 | 특수 Acquire: Settlement 또는 생산 Development |
  | 교역형 | 특수 Acquire: Ship 또는 Livestock |
  | 창고형 | 특수 Sell |
  | 숙소형 | Population +4 |
  | 금고형 | Gold |
  | 망루형 | Build Effect 없음, 기본 VP +3 |

- **Livestock**: 소·양·말 3종(`Tile.Trait.Livestock.Cattle/Sheep/Horse`)이다. 기본 VP가 마릿수이고, Era 끝에 Food 1을 생산한다. City Ring 밖에만 놓을 수 있다. 인접 보너스는 같은 Pasture 안에 있는 같은 동물 타일들의 기본 VP 합이다. 에셋은 동물 × 마릿수(`DA_Tile_Sheep2` 등) 9개이고, 마릿수는 고대·고전 2, 중세·르네상스 3, 산업 4이다.
- **Mining Trait**: `Tile.Trait.Mining`. 채석장, 광산, 탄광에 붙인다.

## 시대별 타일

시대마다 40장이고, 무작위로 섞어 Market에 Sector당 (인원 + 1)장씩 깐다. 4인이면 30장이 깔린다. 아래 Military 타일(병영, 성벽)은 이 40장과 따로 Market 더미에 더 들어간다(#182). 산업 Era의 `DA_Tile_IndustrialCity`는 어느 더미에도 넣지 않는다. 구성은 버건디의 성 일반 뒷면 타일의 비율을 따른다.

| 분류 | 장수 | 산업 Era |
|---|---|---|
| Building | 16 | 18 |
| Livestock | 6 | 6 |
| Ship | 6 | 7 |
| Settlement | 5 | 0 |
| 생산 Development | 6 | 8 |
| Wonder | 1 | 1 |

지식(노란색) 타일은 Market 타일이 아니다(ADR-0009). 지식의 몫은 패시브형 Building이 맡는다.

지형 약자는 P 평원, H 언덕, R 강, C 해안, M 산이다. 비용과 생산 표기: G Gold, F Food, M Materials, L Luxuries. Build 비용은 Wonder와 Military 타일만 있고 Materials로만 낸다(#160). 나머지 타일은 비용이 없다(-). Wonder 비용은 Era가 지날수록 3M부터 7M까지 오른다. 에셋의 비용은 `Scripts/content/t160_materials_build_costs.py`로 다시 맞출 수 있다.

### 모든 Era 공통

| 에셋 | 이름 | 분류 | 장수 | 지형 | VP | 생산 | Build Effect | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|
| DA_Tile_Ship | 배 | Ship | 6 (산업 7) | R C | 1 | - | Storehouse Sector 하나의 Ware 전부, Play Order Track +1 | - |
| DA_Tile_Sheep2 / Cattle2 / Horse2 | 양·소·말 떼 (2) | Livestock | 고대·고전 각 2 | P H | 2 | 1F | - | Pasture 안 같은 동물 |
| DA_Tile_Sheep3 / Cattle3 / Horse3 | 양·소·말 떼 (3) | Livestock | 중세·르네상스 각 2 | P H | 3 | 1F | - | Pasture 안 같은 동물 |
| DA_Tile_Sheep4 / Cattle4 / Horse4 | 양·소·말 떼 (4) | Livestock | 산업 각 2 | P H | 4 | 1F | - | Pasture 안 같은 동물 |

`DA_Tile_Sheep2`는 기존 `DA_Tile_Pasture`(목초지)의 이름을 바꾼 것이다(#182). 가축 에셋은 모두 인접 보너스 `SameAnimalInPasture` 1을 갖는다.

### Military 타일 (#159)

Military는 Barbarian 페널티를 막는 영지 합계 값이다(GLOSSARY의 **Military**). 모든 Era의 Market에 Military 타일이 나온다. Military 타일과 Wonder만 Build 비용이 있고, 비용은 Materials로 낸다(#160).

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | Military |
|---|---|---|---|---|---|---|---|
| DA_Tile_Barracks | **병영** | Building | 모든 Era 3 | P H R | 2M | 1 | 2 |
| DA_Tile_Walls | **성벽** | Building | 고전부터 각 2 | P H R | 3M | 1 | 3 |

Military 타일 말고도 Wonder 두 개가 Military를 준다(#154 이야기 30): **대등대 2**, **대성당 3**. 나머지 Wonder는 0이다. Wonder는 원래 Materials 비용이 있으므로(#160) 비용 규칙은 그대로다. 병영·성벽 에셋은 `Scripts/content/t159_military_tiles.py`로, Wonder의 Military는 `Scripts/content/t154_wonder_military.py`로 다시 맞출 수 있다.

### 고대 (Ancient)

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | 생산(Era 끝) | Build Effect | Passive | 문화/과학 | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DA_Tile_Village | 마을 | Settlement | 5 | P H R | - | 1 | - | Free Action 1 | - | - | - |
| DA_Tile_Farm | 농장 | Development | 3 | P R | - | 1 | 1F | - | - | - | 강 +1 |
| DA_Tile_Quarry | 채석장 | Development | 3 | H | - | 1 | 1M | - | Development Build 시 ±1 | - | - |
| DA_Tile_TradingPost | 교역소 | Building (금고형) | 4 | P R | - | 1 | - | 2G | - | - | - |
| DA_Tile_ChieftainsHall | **족장의 집** | Building (건설자) | 3 | P H R | - | 1 | - | 특수 Build | - | 문화 1 | - |
| DA_Tile_Watchtower | **망루** | Building (망루형) | 3 | H | - | 4 | - | - | - | 문화 1 | - |
| DA_Tile_Shrine | 사당 | Building | 3 | P H R | - | 1 | - | - | Grow 시 Population +1 | 문화 1 | - |
| DA_Tile_Oracle | **신탁소** | Building | 3 | P H | - | 1 | - | - | Settlement Build 시 ±1 | 과학 2 | - |
| DA_Tile_MegalithTemple | 거석 신전 | Wonder | 1 | P H | 3M | 3 | - | - | 게임 끝 6 VP | 문화 2 | - |

### 고전 (Classical)

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | 생산 | Build Effect | Passive | 문화/과학 | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DA_Tile_Town | 도시 | Settlement | 5 | P H R | - | 2 | - | Free Action 1 | - | - | - |
| DA_Tile_IrrigatedFarm | 관개 농지 | Development | 2 | P R | - | 2 | 2F | - | - | - | 강 +1 |
| DA_Tile_Mine | 광산 | Development | 2 | H | - | 2 | 1G 1M | - | Era 끝 Mining 타일당 Population +1 | - | - |
| DA_Tile_Vineyard | 포도원 | Development | 2 | P H | - | 2 | 1L | - | - | - | - |
| DA_Tile_Amphitheater | 원형극장 | Building (숙소형) | 3 | P H R | - | 2 | - | *Population +4* | - | 문화 2 | Settlement +1 |
| DA_Tile_Forum | **포럼** | Building (교역형) | 3 | P R | - | 2 | - | 특수 Acquire: Ship 또는 Livestock | - | 문화 2 | - |
| DA_Tile_Granary | **곡물 창고** | Building (창고형) | 3 | P R | - | 2 | - | 특수 Sell | - | 문화 1 | - |
| DA_Tile_Library | 도서관 | Building | 4 | P H R | - | 2 | - | - | Acquire 시 ±1 | 과학 2 | - |
| DA_Tile_Stables | **마구간** | Building | 3 | P H | - | 2 | - | - | Livestock Build 시 +1 VP | 과학 1 | - |
| DA_Tile_GreatLighthouse | 대등대 | Wonder | 1 | *P R* | 4M | 4 | - | 3G | 게임 끝 7 VP | *Military 2* | - |

### 중세 (Medieval)

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | 생산 | Build Effect | Passive | 문화/과학 | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DA_Tile_CastleTown | 성채 도시 | Settlement | 5 | P H R | - | 2 | - | Free Action 1 | - | - | - |
| DA_Tile_Manor | 장원 | Development | 3 | P R | - | 2 | 1G 2F | - | - | - | - |
| DA_Tile_Workshop | 공방 | Development | 3 | H R | - | 2 | 2M | - | Building Build 시 ±1 | - | - |
| DA_Tile_Marketplace | 시장 | Building (금고형) | 4 | P R | - | 2 | - | 3G | - | - | Development +1 |
| DA_Tile_GuildHall | **길드 회관** | Building (공방형) | 3 | P R | - | 2 | - | 특수 Acquire: Building | - | 문화 2 | - |
| DA_Tile_Diocese | **교구청** | Building (개척형) | 3 | P H | - | 3 | - | 특수 Acquire: Settlement 또는 생산 Development | - | 문화 2 | - |
| DA_Tile_Monastery | 수도원 | Building | 3 | H | - | 3 | - | - | 게임 끝 Building당 1 VP | 문화 2, 과학 1 | - |
| DA_Tile_University | 대학 | Building | 3 | P R | - | 3 | - | - | *Sell 시 Population +1* | 과학 3 | - |
| DA_Tile_GrandCathedral | 대성당 | Wonder | 1 | P H | 5M | 5 | - | - | 게임 끝 8 VP | 문화 4, *Military 3* | - |

### 르네상스 (Renaissance)

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | 생산 | Build Effect | Passive | 문화/과학 | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DA_Tile_PortCity | 항구 도시 | Settlement | 5 | P R | - | 3 | - | Free Action 1 | - | - | - |
| DA_Tile_Plantation | 플랜테이션 | Development | 3 | P R | - | 3 | 2L | - | - | - | - |
| DA_Tile_Harbor | *항구 (조선소에서 바뀜)* | Development | 3 | C | - | 3 | 2G | - | *Sell 시 +1G* | - | - |
| DA_Tile_Bank | 은행 | Building (금고형) | 4 | P R | - | 3 | - | 5G | - | - | - |
| DA_Tile_CustomsHouse | **세관** | Building (창고형) | 3 | P R | - | 3 | - | 특수 Sell | - | 문화 3 | - |
| DA_Tile_Theater | 극장 | Building | 3 | P H R | - | 3 | - | - | 게임 끝 Settlement당 2 VP | 문화 3 | Building +1 |
| DA_Tile_Observatory | 천문대 | Building | 3 | H | - | 3 | - | - | *Ship·Livestock Build 시 ±1* | 과학 4, 인접 Mountain당 과학 +1 | - |
| DA_Tile_PrintingHouse | **인쇄소** | Building | 3 | P R | - | 3 | - | - | Sell 시 +1G | 과학 3 | - |
| DA_Tile_RoyalAcademy | 왕립 학술원 | Wonder | 1 | P R | 6M | 6 | - | - | 게임 끝 9 VP | 문화 2, 과학 4 | - |

### 산업 (Industrial)

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | 생산 | Build Effect | Passive | 문화/과학 | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DA_Tile_Factory | 공장 | Development | 4 | P H R | - | 4 | 2G 1M | - | 게임 끝 Development당 1 VP | - | - |
| DA_Tile_CoalMine | 탄광 | Development | 4 | H | - | 4 | 1G 2M | - | - | - | - |
| DA_Tile_RailwayStation | 철도역 | Building (건설자) | 4 | P R | - | 4 | - | *특수 Build* | - | - | Development +1 |
| DA_Tile_ClockTower | **시계탑** | Building (망루형) | 4 | P H R | - | 7 | - | - | - | 문화 3 | - |
| DA_Tile_Museum | 박물관 | Building | 3 | P H R | - | 4 | - | - | 게임 끝 Wonder당 3 VP | 문화 4 | - |
| DA_Tile_ResearchLab | 연구소 | Building | 4 | P H R | - | 4 | - | - | *게임 끝 Sell한 Ware 종류당 3 VP* | 과학 4 | - |
| DA_Tile_Fairground | **품평회장** | Building | 3 | P H | - | 4 | - | - | 게임 끝 Livestock 동물 종류당 4 VP | 과학 2 | - |
| DA_Tile_ExpositionHall | 박람회장 | Wonder | 1 | P R | 7M | 7 | - | - | 게임 끝 10 VP | 문화 3, 과학 3 | - |

**굵게** 쓴 이름은 새 타일이고, *기울임*은 이번에 바뀐 값이다. Coast에는 Ship과 Harbor만, Mountain에는 아무 타일도 놓을 수 없으므로(GLOSSARY의 **Terrain**) 다른 타일의 지형에서 C와 M을 뺐다. 항구(Harbor)는 조선소 자리를 대신해 르네상스 Market에 3장 나온다. 르네상스 Black Market에는 항구가 없다(아래 표). 교구청의 "생산 Development"는 가축을 뺀 Development이고, 에셋은 `LimitedAcquireExcludedTraits`에 `Tile.Trait.Livestock`을 둔다. 원형극장의 Population +4는 `OnBuildEffects`의 `GE_BuildEffect_Population4`(`/Game/Data/Effects`)로 준다(#181). "X 시 ±1" Passive(채석장, 도서관, 공방, 신탁소, 천문대)는 주사위 보정 Passive(`DieAdjust`, #65)로 넣었다. 천문대의 "Ship·Livestock"은 조건을 Ship 분류로 두고 `AlsoTargetTraits`에 `Tile.Trait.Livestock`을 둔다. 사당의 "Grow 시 Population +1"은 행동 보너스 Passive(`ActionBonus`, #64)이고, `Scripts/content/t064_shrine_grow_bonus.py`로 다시 맞출 수 있다. 광산의 "Era 끝 Mining 타일당 Population +1"은 Era 끝 추가 수입 Passive(`EraEndIncome`, #63)이고, 광산 자신도 센다. Mining Trait과 함께 `Scripts/content/t063_mining_income.py`로 다시 맞출 수 있다. 지형 제한과 항구는 `Scripts/content/t164_coast_mountain_harbor.py`로 다시 맞출 수 있다. 산업 Era에는 Settlement를 넣지 않는다. 마지막 Era에는 새 도시로 City Completion을 노릴 시간이 거의 없기 때문이다.

Market에 나오는 Science 합계는 고대 6, 고전 11, 중세 12, 르네상스 21, 산업 22이다. Technology 기준치(#167)는 이 공급량에 맞춰 정한다.

## Black Market 타일

Market 타일과 따로 둔 Black Market 전용 타일이다. Era마다 10장이고, Era가 시작할 때 그중 무작위로 8장을 깐다. 인원수와 상관없다. Purchase는 2 Gold이고 Player마다 Round당 1회이다(GLOSSARY의 **Black Market**, **Purchase**). Wonder는 넣지 않는다. 타일 종류는 그 Era Market의 타일과 같고, 장수만 따로 센다.

구성은 버건디의 성 검은 뒷면 타일 40장(건물 16 + 지식 6 = 22, 가축 8, 배 6, 성 2, 광산 2)의 1.25배다.

| Era | Building | Livestock | Ship | 기타 | 합 |
|---|---|---|---|---|---|
| 고대 | 5종 각 1 | 양2, 소2 | 2 | 마을 1 | 10 |
| 고전 | 도서관 2, 나머지 4종 각 1 | 말2, 양2 | 1 | 광산 1 | 10 |
| 중세 | 5종 각 1 | 소3, 말3 | 2 | 성채 도시 1 | 10 |
| 르네상스 | 은행 2, 나머지 4종 각 1 | 양3, 소3 | 1 | 플랜테이션 1 | 10 |
| 산업 | 철도역 2, 나머지 4종 각 1 | 말4, 양4 | 1 | 공장 1 | 10 |
| **합** | **28** | **10** | **7** | **5** | **50** |

## Barbarian 카드 (#161)

각 Era가 시작할 때 그 Era의 후보 중 한 장을 무작위로 공개한다(`UDoEEraDefinition::BarbarianCards`). 시대 끝, Culture 점수 전에 Military가 가장 낮은 Player 모두(동점과 전원 0 포함)가 손실을 받는다. 손실은 가진 만큼에서 멈추고 타일은 잃지 않는다(GLOSSARY의 **Barbarian**). 수치는 초기값이다. 에셋은 `/Game/Data/Barbarians`에 있고 `Scripts/content/t161_barbarian_cards.py`로 다시 만들 수 있다.

| Era | 에셋 | 이름 | 손실 |
|---|---|---|---|
| 고대 | DA_Barbarian_Raiders | 약탈자 | 2G |
| 고대 | DA_Barbarian_Herders | 유목민 습격 | 2F |
| 고전 | DA_Barbarian_Pirates | 해적 | 2G 1L |
| 고전 | DA_Barbarian_Warband | 전투 부대 | 2M 1VP |
| 중세 | DA_Barbarian_Horde | 대군세 | 3G 2VP |
| 중세 | DA_Barbarian_Vikings | 바이킹 | 2M 1L 2VP |
| 르네상스 | DA_Barbarian_Mercenaries | 용병 반란 | 4G 3VP |
| 르네상스 | DA_Barbarian_Rebels | 반란군 | 2F 2M 3VP |
| 산업 | DA_Barbarian_Insurgents | 폭동 | 5G 4VP |
| 산업 | DA_Barbarian_Anarchists | 무정부주의자 | 3M 2L 4VP |

## Great Person (Market 밖, City Completion 보상)

| 에셋 | 이름 | Upgrade 가능 분류 |
|---|---|---|
| DA_GreatPerson_MasterBuilder | 명장 | Development |
| DA_GreatPerson_Scholar | 학자 | Building |
| DA_GreatPerson_Polymath | 박학자 | Development, Building |

City Completion으로 Great Person을 주는 일과, Market 밖에 있는 Great Person 에셋을 게임에 등록하는 일은 #84에서 한다.

> **2026-11-30 변경 (ADR-0006)**: Inspire가 없어지면서 "Upgrade 가능 분류" 열도 없어진다(#81). 위인은 규칙 예외 Passive(#85)나 일회성 효과(#86) 중 하나를 갖고, 위인 수는 약 12명으로 늘린다. Upgrade는 이제 Wonder가 표시한 hex에서 생긴다(#82, #43). 이 표는 #15에서 다시 쓴다.

## Technology (#167, #168, ADR-0009)

영지 Science 합계가 기준치 3, 6, 10, 15, 21, 28, 36, 45(`Source/DynastyOfEras/Public/Rules/DoETechnologies.h`의 `ScienceThresholds`, 모든 플레이어 공통, 초기화 없음)에 닿을 때마다 하나를 고른다. Science를 더하는 기술을 배워 기준치에 닿아도 하나를 더 고른다. 목록은 `DA_GameRules_Standard`의 `Technologies`이고 `Scripts/content/t168_technologies.py`가 만든다(#167의 `t167_technologies.py`를 포함한다). 시대마다 3~4개이다.

효과 종류(`EDoETechnologyEffectKind`)는 넷이다. 어느 것도 Build를 막지 않는다.

- **TileProduction**: 조건에 맞는 타일마다 시대 끝 Production 추가
- **TileValue**: 조건에 맞는 타일마다 Culture, Science, Military 중 하나 추가(영지 합계, HUD, Barbarian, 시대 끝 Culture 순위, Technology 기준치에 모두 반영)
- **ChopMaterials**: Chop할 때마다 Materials 추가
- **ShipStorehouseSectors**: Ship이 고른 Storehouse Sector 다음 구역(6 다음은 1)의 Ware도 가져온다. 여러 기술이면 더한다.

조건은 Terrain, 타일 카테고리, Trait(`Tile.Trait.*`) 중 하나이고 TileProduction과 TileValue만 쓴다.

| 에셋 | 이름 | 시대 | 선행 기술 | 효과 |
|---|---|---|---|---|
| DA_Technology_Agriculture | 농업 | 고대 | 없음 | 시대 끝 개발 타일마다 식량 +1 |
| DA_Technology_Mining | 채광 | 고대 | 없음 | 시대 끝 언덕 위 타일마다 자재 +1 |
| DA_Technology_BronzeWorking | 청동기 | 고대 | 없음 | Chop마다 자재 +1 |
| DA_Technology_Sailing | 항해술 | 고대 | 없음 | Ship이 다음 Storehouse Sector도 가져옴 |
| DA_Technology_Currency | 화폐 | 고전 | 채광 | 시대 끝 건물 타일마다 금 +1 |
| DA_Technology_Irrigation | 관개 | 고전 | 농업 | 시대 끝 강 위 타일마다 식량 +1 |
| DA_Technology_IronWorking | 철기 | 고전 | 청동기 | 언덕 위 타일마다 Military +1 |
| DA_Technology_Philosophy | 철학 | 고전 | 없음 | 정착지 타일마다 Culture +1 |
| DA_Technology_Engineering | 공학 | 중세 | 채광 | 시대 끝 건물 타일마다 자재 +1 |
| DA_Technology_Feudalism | 봉건제 | 중세 | 철기 | 정착지 타일마다 Military +1 |
| DA_Technology_Theology | 신학 | 중세 | 철학 | 건물 타일마다 Culture +1 |
| DA_Technology_Astronomy | 천문학 | 르네상스 | 없음 | 언덕 위 타일마다 Science +1 |
| DA_Technology_Navigation | 항법 | 르네상스 | 항해술 | Ship이 Storehouse Sector 하나를 더 가져옴 |
| DA_Technology_Banking | 은행업 | 르네상스 | 화폐 | 시대 끝 정착지 타일마다 금 +1 |
| DA_Technology_Gunpowder | 화약 | 르네상스 | 봉건제 | 건물 타일마다 Military +1 |
| DA_Technology_Industrialization | 산업화 | 산업 | 공학 | 시대 끝 개발 타일마다 자재 +1 |
| DA_Technology_Railroad | 철도 | 산업 | 청동기 | Chop마다 자재 +2 |
| DA_Technology_ScientificMethod | 과학적 방법 | 산업 | 천문학 | 정착지 타일마다 Science +1 |

## Territory 지도 (DA_TerritoryMap_Standard)

37칸(반지름 3)으로, 평원 9(Capital 포함), 언덕 7, 숲 5, 강 6, 해안 6, 산 4칸이다. 북쪽은 산과 언덕, 남쪽은 강과 해안이다. 축 좌표에서 위가 r = -3이고, `*`가 Capital (0, 0)이다.

```
   M M M M
  H H F H H
 H F P H P F
F P P * P P H
 R R R R R R
  C F P P C
   C C C C
```

숲(F)은 #162에서 들어왔다. Capital 옆에는 숲이 없다. 게임을 시작할 때 숲 칸마다 Chop 숫자(1~6)를 한 번 뽑고, 모든 Player의 Territory에서 같은 칸은 같은 숫자다. 숲에 지을 수 있는 타일은 타일의 허용 Terrain으로 정한다. 지금은 숲을 허용하는 타일이 없어서, 숲은 Chop해야 쓸 수 있다. 다시 만들려면 `Scripts/content/t162_forest_map.py`를 실행한다.

Capital의 이웃은 평원 3, 언덕 1, 강 2칸이다.

## 그 밖의 에셋

- **DA_Leader_Warrior** (`Data/Leaders`): 이름은 "왕조의 지도자"이고, 메시는 `SK_CharM_Warrior`, Scale은 약 0.6이다(#96). 메시는 공개 저장소에 없는 서드파티 애셋이다(`docs/content/third-party-assets.md`). `BP_DoEGameMode`의 LeaderDefinition에 연결한다.
- **DA_Scoring_Standard**: ScoringDefinition 기본값을 그대로 쓴다(City Completion 10/8/6/4/2, Era Pioneer 5/2, 문화 순위 3/2/1(과학은 점수 없이 Technology만 얻는다, ADR-0009), Leader 인접 1, 남은 Gold 3개당 1 VP, 남은 재화는 0점).
- **DA_Era_Ancient … DA_Era_Industrial**: 위 표의 장수대로 만든다. `BP_DoEGameMode`의 Eras, TerritoryMap, Scoring에 연결한다.

## 40분 목표 계산

한 게임은 5 Era × 3 Round × 2 Lap이라 Player 한 명이 30번 행동한다. 4인이면 120차례이다. 차례당 평균 20초면 40분이 된다. 행동 시간 제한은 30초이다.
