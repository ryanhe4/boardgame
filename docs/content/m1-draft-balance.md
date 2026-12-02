# M1 초안 밸런스 (#15)

에이전트가 만든 **초안**이다. 사람이 플레이테스트(#16)로 조정한다. 에셋은 `Content/Data/` 아래에 있고, 이 표와 에셋이 다르면 에셋이 맞다.

## 경제 규칙 (버건디의 성 방식, `Source/DynastyOfEras/Public/Rules/DoEEconomy.h`)

- **시작 자원**: Gold 1, 상품 3개(Food·Materials·Luxuries 중 무작위), Population은 플레이 순서대로 1/2/3/4.
- **Production**: 놓인 Development만 매 Era 끝에 생산한다. 마지막 Era 생산은 게임 종료 점수(남은 자원 3개당 1 VP)에 들어간다.
- **Build Effect**: 타일을 Build할 때 한 번 받는 것. 자원이거나 **Free Action**이다. Free Action은 Action Die 없이 고른 값(1–6)으로 하는 Acquire·Build·Trade·Grow 하나이다(#55).
- **Passive**: 놓인 순간부터 계속 적용되는 것(#56, ADR-0005). 같은 타일 종류는 몇 장이든 한 번만 적용되고, 점수는 게임 끝에만 준다. 표기는 다음과 같다.
  - 보정: "X 시 ±1"은 그 행동에서 Action Die를 공짜로 ±1 한다(선택, 6↔1 순환, Population 보정과 함께 쓸 수 있음).
  - 보너스: "X 시 +…"는 그 행동을 할 때 더 받는다.
  - Era 끝: "Era 끝 …당 +…"는 Production 때 더 받는다.
  - 게임 끝: "게임 끝 …당 N VP" 또는 "게임 끝 N VP"(조건 없음, Wonder).
- **배정 기준**: Capital을 뺀 Settlement는 모두 Free Action 1을 준다. Building 한 종류는 Build Effect와 Passive 중 하나만 가진다. Passive가 있는 Development는 Era마다 1종이다. 고대·고전은 Building이 2종뿐이라 즉시형과 패시브형을 1종씩 둔다.
- **Mining Trait**: `Tile.Trait.Mining`. 채석장, 광산, 탄광에 붙인다.

## 시대별 타일

시대마다 30장으로, 4인 Market(6 Sector × 5장)을 정확히 채운다. 지형 약자는 P 평원, H 언덕, R 강, C 해안, M 산이다. 비용과 생산 표기: G Gold, F Food, M Materials, L Luxuries.

### 고대 (Ancient)

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | 생산(Era 끝) | Build Effect | Passive | 문화/과학 | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DA_Tile_Village | 마을 | Settlement | 4 | P H R C | - | 1 | - | Free Action 1 | - | - | - |
| DA_Tile_Farm | 농장 | Development | 6 | P R | - | 1 | 1F | - | - | - | 강 +1 |
| DA_Tile_Pasture | 목초지 | Development | 5 | P H | - | 1 | 1F | - | - | - | 언덕 +1 |
| DA_Tile_Quarry | 채석장 | Development | 5 | H M | - | 1 | 1M | - | Development Build 시 ±1 | - | - |
| DA_Tile_Shrine | 사당 | Building | 4 | P H R C | 1M | 1 | - | - | Grow 시 Population +1 | 문화 1 | - |
| DA_Tile_TradingPost | 교역소 | Building | 5 | P R C | - | 1 | - | 2G | - | - | - |
| DA_Tile_MegalithTemple | 거석 신전 | Wonder | 1 | P H | 3M | 3 | - | - | 게임 끝 6 VP | 문화 2 | - |

### 고전 (Classical)

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | 생산 | Build Effect | Passive | 문화/과학 | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DA_Tile_Town | 도시 | Settlement | 4 | P H R C | 1F | 2 | - | Free Action 1 | - | - | - |
| DA_Tile_IrrigatedFarm | 관개 농지 | Development | 5 | P R | 1M | 2 | 2F | - | - | - | 강 +1 |
| DA_Tile_Mine | 광산 | Development | 5 | H M | 1F | 2 | 1G 1M | - | Era 끝 Mining 타일당 Population +1 | - | - |
| DA_Tile_Vineyard | 포도원 | Development | 5 | P H | 1F | 2 | 1L | - | - | - | - |
| DA_Tile_Amphitheater | 원형극장 | Building | 4 | P H R C | 2M | 2 | - | Free Action 1 | - | 문화 2 | Settlement +1 |
| DA_Tile_Library | 도서관 | Building | 6 | P H R C | 1G 1M | 2 | - | - | Acquire 시 ±1 | 과학 2 | - |
| DA_Tile_GreatLighthouse | 대등대 | Wonder | 1 | C | 2G 3M | 4 | - | 3G | 게임 끝 7 VP | - | - |

### 중세 (Medieval)

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | 생산 | Build Effect | Passive | 문화/과학 | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DA_Tile_CastleTown | 성채 도시 | Settlement | 4 | P H R C | 1F 1M | 2 | - | Free Action 1 | - | - | - |
| DA_Tile_Manor | 장원 | Development | 5 | P R | 1M | 2 | 1G 2F | - | - | - | - |
| DA_Tile_Workshop | 공방 | Development | 5 | H R | 1F | 2 | 2M | - | Building Build 시 ±1 | - | - |
| DA_Tile_Marketplace | 시장 | Building | 5 | P R C | 1M | 2 | - | 3G | - | - | Development +1 |
| DA_Tile_Monastery | 수도원 | Building | 5 | H M | 2M | 3 | - | - | 게임 끝 Building당 1 VP | 문화 2, 과학 1 | - |
| DA_Tile_University | 대학 | Building | 5 | P R | 2G 1M | 3 | - | Free Action 1 | - | 과학 3 | - |
| DA_Tile_GrandCathedral | 대성당 | Wonder | 1 | P H | 4M 2L | 5 | - | - | 게임 끝 8 VP | 문화 4 | - |

### 르네상스 (Renaissance)

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | 생산 | Build Effect | Passive | 문화/과학 | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DA_Tile_PortCity | 항구 도시 | Settlement | 4 | P R C | 2G | 3 | - | Free Action 1 | - | - | - |
| DA_Tile_Plantation | 플랜테이션 | Development | 6 | P R | 1F 1M | 3 | 2L | - | - | - | - |
| DA_Tile_Shipyard | 조선소 | Development | 4 | C | 2M | 3 | 2G | - | Trade 시 +1G | - | - |
| DA_Tile_Bank | 은행 | Building | 5 | P R | 2G 1M | 3 | - | 5G | - | - | - |
| DA_Tile_Theater | 극장 | Building | 6 | P H R C | 1M 1L | 3 | - | - | 게임 끝 Settlement당 2 VP | 문화 3 | Building +1 |
| DA_Tile_Observatory | 천문대 | Building | 4 | H M | 2G 2M | 3 | - | Free Action 1 | - | 과학 4 | - |
| DA_Tile_RoyalAcademy | 왕립 학술원 | Wonder | 1 | P R | 4G 3M | 6 | - | - | 게임 끝 9 VP | 문화 2, 과학 4 | - |

### 산업 (Industrial)

| 에셋 | 이름 | 분류 | 장수 | 지형 | 비용 | VP | 생산 | Build Effect | Passive | 문화/과학 | 인접 보너스 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| DA_Tile_IndustrialCity | 공업 도시 | Settlement | 4 | P H R C | 2G 1M | 3 | - | Free Action 1 | - | - | - |
| DA_Tile_Factory | 공장 | Development | 6 | P H R | 2M | 4 | 2G 1M | - | 게임 끝 Development당 1 VP | - | - |
| DA_Tile_CoalMine | 탄광 | Development | 5 | H M | 1G 1F | 4 | 1G 2M | - | - | - | - |
| DA_Tile_RailwayStation | 철도역 | Building | 5 | P R | 1G 2M | 4 | - | Free Action 1 | - | - | Development +1 |
| DA_Tile_Museum | 박물관 | Building | 5 | P H R C | 2G 1L | 4 | - | - | 게임 끝 Wonder당 3 VP | 문화 4 | - |
| DA_Tile_ResearchLab | 연구소 | Building | 4 | P H R C | 3G 1M | 4 | - | - | 게임 끝 Trade한 자원 종류당 2 VP | 과학 4 | - |
| DA_Tile_ExpositionHall | 박람회장 | Wonder | 1 | P R | 5G 4M | 7 | - | - | 게임 끝 10 VP | 문화 3, 과학 3 | - |

에셋에는 표의 Build Effect 자원과 게임 끝 점수 Passive(Wonder 5종, 수도원, 극장, 공장, 박물관)(#60), 그리고 Free Action(#59)이 있다. 나머지 Passive는 #63–#66에서 넣는다.

## Black Market 타일

Market 타일과 따로 둔 Black Market 전용 타일이다. 버건디의 성의 검은 뒷면 타일 44장을 따른다. Era가 시작할 때 그 Era의 전용 타일에서 무작위로 8장을 깔며, 인원수와 상관없다. Purchase는 2 Gold이고 Player마다 Round당 1회이다(GLOSSARY의 **Black Market**, **Purchase**). Wonder는 넣지 않는다. 타일 종류는 그 Era Market의 타일과 같고, 장수만 따로 센다.

버건디의 성 분류 대응: 건물 16 + 지식 6 → Building 22, 동물 8 + 배 6 + 광산 4 → Development 18, 성 4 → Settlement 4.

| Era | Settlement | Development | Building | 합 |
|---|---|---|---|---|
| 고대 | 마을 1 | 농장 1, 목초지 2, 채석장 1 | 사당 2, 교역소 2 | 9 |
| 고전 | 도시 1 | 관개 농지 1, 광산 1, 포도원 2 | 원형극장 2, 도서관 2 | 9 |
| 중세 | 성채 도시 1 | 장원 2, 공방 1 | 시장 2, 수도원 1, 대학 2 | 9 |
| 르네상스 | 항구 도시 1 | 플랜테이션 2, 조선소 2 | 은행 2, 극장 1, 천문대 1 | 9 |
| 산업 | - | 공장 1, 탄광 2 | 철도역 2, 박물관 2, 연구소 1 | 8 |
| **합** | **4** | **18** | **22** | **44** |

산업 Era에는 Settlement를 넣지 않는다. 마지막 Era에는 새 도시로 City Completion을 노릴 시간이 거의 없다.

## Great Person (Market 밖, City Completion 보상)

| 에셋 | 이름 | Upgrade 가능 분류 |
|---|---|---|
| DA_GreatPerson_MasterBuilder | 명장 | Development |
| DA_GreatPerson_Scholar | 학자 | Building |
| DA_GreatPerson_Polymath | 박학자 | Development, Building |

City Completion으로 Great Person을 주는 일과, Market 밖에 있는 Great Person 에셋을 게임에 등록하는 일은 #84에서 한다.

> **2026-11-30 변경 (ADR-0006)**: Inspire가 없어지면서 "Upgrade 가능 분류" 열도 없어진다(#81). 위인은 규칙 예외 Passive(#85)나 일회성 효과(#86) 중 하나를 갖고, 위인 수는 약 12명으로 늘린다. Upgrade는 이제 Wonder가 표시한 hex에서 생긴다(#82, #43). 이 표는 #15에서 다시 쓴다.

## Territory 지도 (DA_TerritoryMap_Standard)

37칸(반지름 3)으로, 평원 13(Capital 포함), 언덕 8, 강 6, 해안 6, 산 4칸이다. 북쪽은 산과 언덕, 남쪽은 강과 해안이다. 축 좌표에서 위가 r = -3이고, `*`가 Capital (0, 0)이다.

```
   M M M M
  H H P H H
 H P P H P P
H P P * P P H
 R R R R R R
  C P P P C
   C C C C
```

Capital의 이웃은 평원 3, 언덕 1, 강 2칸이다.

## 그 밖의 에셋

- **DA_Leader_Warrior** (`Data/Leaders`): 이름은 "왕조의 지도자"이고, 메시는 `SK_CharM_Warrior`, Scale은 약 0.6이다(#96). 메시는 공개 저장소에 없는 서드파티 애셋이다(`docs/content/third-party-assets.md`). `BP_DoEGameMode`의 LeaderDefinition에 연결한다.
- **DA_Scoring_Standard**: ScoringDefinition 기본값을 그대로 쓴다(City Completion 10/8/6/4/2, Era Pioneer 5/2, 문화·과학 순위 3/2/1, Leader 인접 1, 남은 자원 3개당 1 VP).
- **DA_Era_Ancient … DA_Era_Industrial**: 위 표의 장수대로 만든다. `BP_DoEGameMode`의 Eras, TerritoryMap, Scoring에 연결한다.

## 40분 목표 계산

한 게임은 5 Era × 3 Round × 2 Lap이라 Player 한 명이 30번 행동한다. 4인이면 120차례이다. 차례당 평균 20초면 40분이 된다. 행동 시간 제한은 30초이다.
