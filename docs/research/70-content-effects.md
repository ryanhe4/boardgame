# 표준 콘텐츠가 쓰는 효과와 구현·열린 이슈 대조 (2026-11-30, main 8dc3da2 기준)

지도 "M1 플레이 가능한 전체 라운드 루프"(#68)의 티켓 "표준 콘텐츠가 쓰는 효과와 구현·열린 이슈 대조"(#70)의 조사 결과입니다. 기준 문서는 `docs/content/m1-draft-balance.md`, 기준 코드는 `Source/DynastyOfEras`입니다. 에셋 확인은 `.uasset` 이름 테이블 검색으로 했습니다(에디터로 열어 보지는 않음).

분류: **구현됨** / **열린 이슈(번호)** / **이슈 없음**.

## 1. 효과·규칙 종류별

| 효과·규칙 | 쓰는 콘텐츠 | 분류 | 근거 |
|---|---|---|---|
| 비용 지불 | 거의 모든 타일 | 구현됨 | `DoEEconomy.h`, Build Ability |
| Era 끝 Production | Development 전부 | 구현됨 | `ApplyEraEndProduction` |
| Build Effect 자원 (교역소 2G, 대등대 3G, 시장 3G, 은행 5G) | 4종 | 구현됨 | Build Ability가 `Tile.Spec->BuildEffect`를 지급 |
| 기본 VP | 전부 | 구현됨 | `BuildVictoryPoints` |
| 인접 보너스 (지형·분류·타일 종류) | 농장, 목초지, 관개 농지, 원형극장, 시장, 극장, 철도역 | 구현됨 | `FAdjacencyBonus`, 놓인 이웃 쪽 보너스도 계산 |
| Leader 인접 1 VP, Leader 이동 | Scoring | 구현됨 | `BuildVictoryPoints`, `MoveLeader` |
| 문화·과학 순위 점수 (Era 끝) | Building·Wonder | 구현됨 | `ApplyEraEndScoring` |
| City Completion VP, Era Pioneer | Settlement | 구현됨 | `FindCitiesCompletedBy`, `RecordCityCompletion` |
| 남은 자원 3개당 1 VP, 동점 처리 | Scoring | 구현됨 | `EndGameVictoryPoints`, `FindWinners` |
| Passive: 게임 끝 점수 (Wonder 5종, 수도원, 극장, 공장, 박물관) | 9종 | 구현됨 | #60 (닫힘), 에셋 반영 완료 |
| Free Action (Build Effect) | Settlement 5종(마을·도시·성채 도시·항구 도시·공업 도시), 원형극장, 대학, 천문대, 철도역 | 열린 이슈 | 행동 #59, 거절·시간 제한 #61, Bonus Lap Acquire 금지 #62. 데이터 필드와 에셋 값도 #59가 넣음 |
| Passive: Era 끝 추가 수입 | 광산 | 열린 이슈 | #63. **`Tile.Trait.Mining` 태그는 `DefaultGameplayTags.ini`에만 있고 채석장·광산·탄광 에셋에는 아직 붙어 있지 않음** — #63 범위에 포함됨 |
| Passive: 행동 보너스 | 사당(Grow 시 Population +1), 조선소(Trade 시 +1G) | 열린 이슈 | #64 |
| Passive: 주사위 보정 | 채석장, 도서관, 공방 | 열린 이슈 | #65 |
| Passive: Trade한 자원 종류당 게임 끝 점수 | 연구소 | 열린 이슈 | #66 |
| Golden Age (Gold 2 / Bonus Lap) | 규칙 | 열린 이슈 | #44 (선택), #42 (Bonus Lap 차례). **차례 전 10초 선택 타이머는 스펙 #37에만 있고 어느 구현 이슈에도 없음** |
| Inspire, Great Person 보관, Upgrade 표시 | Great Person 3종 | 구현됨 | #41 (닫힘) |
| **City Completion 때 Great Person 지급** | Great Person 3종 | **이슈 없음** | 아래 3절 |
| **Upgrade 효과** | Great Person 대상 타일 | 열린 이슈이지만 **콘텐츠 없음** | #43은 효과를 적용하는 장치만 다룸. 아래 3절 |

## 2. 상위 이슈의 하위 이슈 상태

### Golden Age 보상을 Bonus Lap으로 (#37)
- 닫힘: FGameFlow에 Bonus Lap 순서 추가 (#39)
- 열림: Bonus Lap 차례 진행 (#42), Golden Age 선택을 Gold 2 또는 Bonus Lap 참가로 바꾸기 (#44)
- #35 "Golden Age 보상: Bonus Lap"은 #37로 대체되어 NOT_PLANNED로 닫힘. 겹치는 남은 일 없음.
- 남은 일: #42, #44, 그리고 **어디에도 없는 10초 선택 타이머**(GameMode, 시간 초과 시 Gold 2, 그 뒤 차례 타이머 시작, 마감 시각 복제).

### Great Person: City Completion 보상과 Inspire로 Upgrade (#38)
- 닫힘: Great Person을 Market에서 빼기 (#40), Great Person 보관·지급과 Inspire로 Upgrade 표시 (#41)
- 열림: Upgrade 효과 적용 (#43)
- #36은 #38로 대체되어 닫힘. 닫으면서 "지급 시점은 #8에 달려 있다"고 했으나 **#8 "규칙 코어: 점수 계산과 게임 종료"는 이미 닫혔고 지급을 하지 않았음**.
- 남은 일: #43, 그리고 **이슈 없는 지급 연결**.

### 스펙: 건물 효과 — Free Action과 Passive (#58)
- 닫힘: Passive 뼈대와 게임 끝 점수 (#60)
- 열림: #59, #61, #62, #63, #64, #65, #66
- 이 스펙은 표준 콘텐츠의 Free Action과 Passive를 빠짐없이 덮음(각 이슈 본문에 표준 콘텐츠 값이 적혀 있음).

## 3. 이슈 없는 빈틈

### 3.1 City Completion → Great Person 지급
- `ADoEPlayerState::GrantGreatPerson`은 테스트에서만 호출됨. Build Ability(`DoEActionAbilities.cpp` 약 133행)는 City Completion에 VP와 Era Pioneer만 줌.
- 또 GameMode는 `TileDefinitions`를 **Era Market 타일에서만** 모음(`StartDynastyGame`). Great Person 에셋은 Market에 없으므로 등록되지 않고, 그래서 `GrantGreatPerson`을 불러도 "action host가 모르는 Great Person"으로 실패함. 콘텐츠 문서의 "게임에 등록하는 것도 #38에서 한다"가 이루어지지 않음.
- 정해지지 않은 규칙: **어떤 Great Person을 주는가**(무작위 풀, Player가 고름, Era별 고정 등), 풀의 크기와 고갈, 한 Build로 여러 City Completion이 나면 여러 명을 주는지(규칙상 "1회마다 1명"이므로 그럴 것), 선택이라면 그 입력 대기와 시간 제한.
- 이것이 없으면 Inspire와 Upgrade는 실제 게임에서 한 번도 쓰이지 않음.

### 3.2 Upgrade 효과의 내용
- GLOSSARY는 Upgrade가 "그 타일의 지속 효과와 점수를 강하게 한다"고 정의하지만, 표준 콘텐츠의 어느 타일에도 Upgrade 효과가 정해져 있지 않음(밸런스 문서에 열이 없음).
- #43은 GameplayEffect 클래스 목록 방식이며 "효과가 없는 타일은 표시만 남는다". 그대로 구현하면 M1에서 Upgrade는 **표시만 하고 아무 효과가 없음**.
- #43의 방식(GameplayEffect)은 ADR-0005(Passive를 순수 규칙 코어의 데이터로)와 결이 다름. Upgrade가 Production·Passive·점수를 바꾸려면 규칙 코어가 알아야 함.
- 결정할 것: Upgrade의 효과 모델(예: Production·문화·과학·VP 고정 가산, 또는 Passive 강화)과 표준 콘텐츠 값.

### 3.3 Golden Age 10초 선택 타이머
- 1절, 2절 참고. #44가 선택지를 바꾸지만 별도 타이머는 범위에 적혀 있지 않음.

## 4. 콘텐츠 데이터 중 비어 있거나 플레이스홀더인 것

| 항목 | 상태 | 맡은 곳 |
|---|---|---|
| Free Action 수 (Settlement 5종 + 4종) | 데이터 필드 자체가 없음 | #59 |
| Passive (광산, 사당, 조선소, 채석장, 도서관, 공방, 연구소) | 비어 있음 | #63–#66 |
| `Tile.Trait.Mining` (채석장, 광산, 탄광) | 태그만 정의, 에셋에 없음 | #63 |
| Upgrade 효과 | 필드도 값도 없음 | #43(필드), 값은 이슈 없음 |
| Great Person 등록 (게임이 정의를 아는 것) | 없음 | 이슈 없음 |
| `DA_Leader_Placeholder` | 이름만, 메시·애니메이션 없음. 코드에서 Leader 정의를 읽는 곳 없음 | #12 (지도 범위 밖) |
| 타일 표시 (`DisplayName`, `Mesh`, `Icon`) | 확인 안 함. 결과 화면·행동 UI에 이름·아이콘이 필요하면 #71에서 확인 | — |
| 장수·Market 구성 | 시대마다 30장, 4인 Market과 일치 | 완료 (#15) |
| Territory 지도, Scoring | 완료 | 완료 (#15) |

## 요약

- 표준 콘텐츠가 쓰는 효과 중 **Free Action과 Passive 네 종류는 모두 #58 아래 열린 이슈가 있음**.
- **이슈 없는 빈틈은 셋**: City Completion 때 Great Person 지급(+ Great Person 정의 등록, 어떤 Great Person을 주는지의 규칙), Upgrade 효과의 내용과 모델, Golden Age 10초 선택 타이머.
- #35, #36은 #37, #38로 대체되어 닫혔고 남은 일이 겹치지 않음. 단 #36이 #8로 미룬 "지급 시점"은 #8이 닫히면서 사라짐.
