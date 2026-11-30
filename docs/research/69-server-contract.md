# UI가 읽고 보내야 하는 서버 계약 (2026-11-30, main 8dc3da2 기준)

지도 "M1 플레이 가능한 전체 라운드 루프"(#68)의 티켓 "UI가 읽고 보내야 하는 서버 계약 목록"(#69)의 조사 결과입니다. 코드만 읽고 정리했습니다. **(없음)** 은 아직 코드에 없는 것, **(이슈)** 는 그것을 다루는 열린 구현 이슈입니다.

## 1. 서버가 Player 입력을 기다리는 지점

| 지점 | 지금 코드 | 제한 시간 | 시간 초과 기본 처리 | 남은 일 |
|---|---|---|---|---|
| 일반 차례 (Lap 1, 2) | `ADoEGameMode::StartTurn` → `SetTurnActive` | `ActionTimeLimitSeconds` 30초, 행동마다 다시 걸림 (`PublishProgress`) | `HandleTurnTimeout`: 가장 낮은 미사용 Action Die로 Grow | — |
| Golden Age 선택 | `State.GoldenAge.Pending` 태그, `Event.Action.ClaimGoldenAge` (Gold 또는 "보너스 행동") | 별도 타이머 없음. 차례 타이머 안에서 고름 | 차례 시간 초과 시 Gold 선택을 먼저 보낸 뒤 Grow | **(이슈)** 선택지를 Gold 2 / Bonus Lap 참가로 바꾸기, 선택 전 다른 행동 금지 (#44). 차례 전 10초 선택 타이머는 #37 스펙에 있으나 맡은 구현 이슈가 불분명 |
| Bonus Lap 차례 | `FGameFlow`에 흐름은 있으나 GameMode가 `JoinBonusLap`을 부르지 않음 (`ETurnEnd::BonusLap`은 그냥 `StartTurn`) | 일반 차례와 같음 (예정) | Grow (예정, `GetTimeoutDie`가 Bonus Lap 주사위 지원) | **(이슈)** 새 Action Die·Acquire 금지 (#42), 참가 (#44) |
| Free Action | **(없음)** | 30초, Free Action마다 다시 걸림 (예정) | 그 Free Action만 사라짐, Grow 없음 (예정) | **(이슈)** #59, 거절·타이머 #61, Bonus Lap에서 Acquire 금지 #62 |
| 게임 종료 | `EndGame` → `Phase = GameOver`, 타이머 해제 | — | — | 입력 기다림 없음 |

## 2. 클라이언트가 보낼 수 있는 요청

**RPC는 하나뿐**: `ADoEPlayerController::ServerRequestAction(FGameplayTag EventTag, FGameplayAbilityTargetDataHandle TargetData)` (BlueprintCallable). 자기 PlayerState의 `HandleActionOnServer`로만 넘깁니다. 거절은 `ClientActionRejected` → `OnActionRejected(EventTag, Rejection)` 델리게이트와 `GetLastActionRejection()`으로 돌아옵니다. **성공 응답은 따로 없습니다**: UI는 복제 상태 변화(주로 `OnTurnStarted`, 속성, `OnTerritoryChanged`)로 성공을 압니다.

인자는 `FDoEActionTargetData` 하나 (`MakeHandle()`로 감쌈). 행동마다 읽는 필드:

| 이벤트 태그 | 읽는 필드 |
|---|---|
| `Event.Action.Acquire` | `ActionDie`, `DieSteps`/`GoldDieSteps`, `MarketSector`, `MarketTile`, `HoldingAreaSlot`(꽉 찼을 때 버릴 슬롯) |
| `Event.Action.Build` | `ActionDie`, 보정, `HoldingAreaSlot`, 대상 헥스 (`SetTargetHex`) |
| `Event.Action.Trade` | `ActionDie`, 보정, `TradeFood`/`TradeMaterials`/`TradeLuxuries`, `TradeFor`(Gold/VP) |
| `Event.Action.Grow` | `ActionDie`, 보정 |
| `Event.Action.Inspire` | `ActionDie`, 보정, 대상 헥스, `GreatPerson` |
| `Event.Action.ClaimGoldenAge` | `GoldenAgeChoice` (Gold / BonusAction) |
| 공통 | `bUseGoldenAgeBonus` — #44에서 없어질 예정 |

주의: 대상 헥스 setter(`SetTargetHex`)는 C++ 전용입니다. 필드가 private `UPROPERTY()`라 **Blueprint/UMG에서 대상 헥스를 채울 방법이 없습니다**. 또 `FDoEActionTargetData`를 핸들로 감싸는 함수(`MakeHandle`)도 C++ 전용이라, UMG에서 직접 요청을 만들려면 Blueprint 함수 라이브러리가 필요합니다 **(없음)**.

거부 사유 `EDoEActionRejection` (BlueprintType): 진입점 사유 4개(`NotServer`, `NotActionEvent`, `TurnNotActive`, `NoAbilityActivated`), 규칙 사유 21개(`InvalidActionDie` … `AlreadyUpgraded`), Ability 사유 4개(`MissingActionData`, `GameNotReady`, `UnknownTile`, `InvalidGoldenAgeChoice`). 예정된 새 사유: Bonus Lap Acquire 불가(#42), Free Action 관련 4개(#59), Free Action 없음 거절(#61). UI는 이 enum을 한국어 String Table 키로 옮기면 됩니다.

## 3. UI가 읽을 복제 상태

| 정보 | 어디서 | 이벤트 | 상태 |
|---|---|---|---|
| 단계·Era·Round·Lap·활성 Player·차례 마감 | `ADoEGameState::GetProgress()` (`FDoEGameProgress`), `GetTurnSecondsRemaining()` | `OnTurnStarted`, `OnEraStarted`, `OnGameOver` | 있음 |
| 플레이 순서 | `GetPlayOrder()` | `OnPlayOrderChanged` | 있음 |
| Market (Sector 1–6의 타일 id) | `GetMarketSector(n)` | `OnMarketChanged` | 있음 |
| 승자 | `GetWinners()` | `OnGameOver` | 있음 |
| Gold·Food·Materials·Luxuries·Population·Victory Points·Action Die 1/2 값 | `UDoEAttributeSet` (GAS 속성, 모두 복제) | 속성 변경 델리게이트 (ASC) | 있음. Blueprint 접근은 GAS 표준 노드 |
| Action Die 사용 여부, 차례 활성, Golden Age 대기 | ASC loose 태그 `State.ActionDie.N.Used`, `State.Turn.Active`, `State.GoldenAge.Pending` | 태그 변경 이벤트 (ASC) | 있음. `GetUsedActionDice`/`IsGoldenAgePending`은 C++ 전용 |
| Territory (지형·타일·Leader 위치) | `ADoEPlayerState::GetTerritoryState()` | `OnTerritoryChanged` | 있음 |
| Holding Area 3칸 | `GetHoldingAreaSlots()` | `OnHoldingAreaChanged` | 있음 |
| 보유 Great Person | `GetGreatPeople()` | **이벤트 없음** (`Replicated`만) | 부분 |
| 남은 Free Action 수 | — | — | **(이슈)** #59가 턴 진행 복제 상태에 넣기로 함 |
| Bonus Lap 선택·Bonus Lap 차례 중 | — | — | **(이슈)** #44, #42 (loose 태그) |
| Golden Age 선택 마감 | — | — | **(없음)** 10초 선택 타이머가 생기면 따로 필요 |
| 타일 정의 (이름·비용·지형·효과) | 복제 아님. 클라이언트는 `DoE::Presentation::FindTileDefinition`(AssetManager `TileDefinition:<id>`)으로 찾음 | — | C++ 전용 |
| **점수 내역** (Era 끝 Culture/Science 순위 점수, City Completion, Era Pioneer, 게임 끝 Passive, 남은 자원 환산) | 모두 `VictoryPoints` 하나에 더해짐 | — | **(없음)** 항목별 내역은 어디에도 남지 않음 |
| 동점 처리 값 (City Completion 수, Gold) | City Completion 수는 Territory에서 다시 셀 수 있음(`CountCityCompletions`, 비공개), Gold는 속성 | — | 부분. 결과 화면이 "왜 이겼나"를 보이려면 공개 함수나 복제 필요 |
| Culture·Science 합계 | `TerritoryCulture`/`TerritoryScience` 규칙 함수 (C++), 타일 정의 필요 | — | 클라이언트 계산 가능, Blueprint 노출 없음 |

## 4. UI가 쓸 규칙 질의 함수

순수 규칙 코어(`Rules/DoEActions.h`)에 하이라이트용 함수가 이미 있고, 클라이언트에서도 Territory가 다시 만들어지므로(`GetTerritory()`) 그대로 쓸 수 있다고 주석에 적혀 있습니다.

| 함수 | 용도 | Blueprint 노출 |
|---|---|---|
| `FindBuildableHexes(Territory, TileSpec, DieValue)` | 그 눈으로 Build 가능한 칸 | 없음 |
| `FindBuildDieValues(Territory, Hex, TileSpec)` | 그 칸에 Build 가능한 눈 | 없음 |
| `FindUpgradableHexes(Territory, GreatPersonSpec)` | Inspire 대상 칸 | 없음 |
| `CheckAcquire`, `CheckTrade`, `CheckDieAdjustment`, `CheckBuildPlacement`, `CheckInspire` | 확정 전에 미리 검사 | 없음 |
| 비용 감당 여부 (`DoEEconomy.h`) | 버튼 비활성화 | 없음 |

**모두 C++ 전용**이고 입력이 `FTerritory`·`FTileSpec`(규칙 타입)이라, UMG에서 쓰려면 `UBlueprintFunctionLibrary` 래퍼(PlayerState + 타일 id + 눈 → 헥스 목록 등)가 필요합니다 **(없음)**. 행동 UI를 C++ 위젯 베이스로 만든다면 래퍼 없이도 됩니다. 이 선택은 #71(화면 흐름 프로토타입)에서 정하면 됩니다.

## 5. 로비 없이 PIE에서 게임이 시작되는 방식

- 코드 경로: `ADoEGameMode::PostLogin` → `AutoStartPlayerCount > 0`이고 참가 Player(비활성·관전 아님) 수가 그 값 이상이면 `StartDynastyGame()`. 그렇지 않으면 아무도 게임을 시작하지 않습니다(Blueprint나 콘솔에서 `StartDynastyGame` 호출 필요).
- `BP_DoEGameMode`는 Era 5개, 지도, 점수 DataAsset을 채웠지만 **`AutoStartPlayerCount`를 바꾸지 않아 기본값 0**입니다(uasset에 속성 이름이 없음). 즉 지금 PIE에서는 게임이 **저절로 시작되지 않습니다**.
- 프로젝트에 **레벨(.umap)이 하나도 없습니다**. `GameDefaultMap`은 엔진 템플릿 `/Engine/Maps/Templates/OpenWorld`, 기본 GameMode는 `GlobalDefaultGameMode=BP_DoEGameMode`. 보드는 `BoardView`/`TerritoryBoard`/`MarketBoard` 액터가 런타임에 스폰합니다.
- 에디터 PIE 설정(사용자별 `Saved/Config`): `PlayNetMode=PIE_ListenServer`, `PlayNumberOfClients=4`. 체크인된 설정이 아니므로 다른 사람·에이전트 환경에서는 다를 수 있습니다.
- PIE에서 Player 수가 고정되지 않음: 리슨 서버 호스트도 Player 한 명이므로 "클라이언트 수"와 `AutoStartPlayerCount`를 맞춰야 합니다.
- 재접속: `RestoreDisconnectedPlayer`가 unique net id로 PlayerState를 되돌려 줌. PIE의 net id로 동작하는지는 확인하지 않았습니다.

## 6. 행동 인자 전달(#28)과 거부 사유 보고(#32)의 실제 상태

**#28 "행동 인자 전달"**: 코드는 커밋 3c7dbd6에서 들어갔습니다(대상 데이터 타입·NetSerialize, 진입점이 `FDoEActionTargetData`만 Ability로 넘김, Server RPC, `ClientActionRejected`). 이슈는 열려 있고 체크박스가 비어 있습니다. 남은 것은 완료 조건 중 **PIE 리슨 서버 + 클라이언트 2개 수동 확인**뿐으로 보이며, 이것은 행동 UI가 생기면 자연히 확인됩니다. 종결 처리 여부는 순서 결정 티켓(#74)에서 정하면 됩니다.

**#32 "거부 사유를 정확히 보고"**: **아직 안 됨**.
- `HandleActionOnServer`(`Private/Game/DoEPlayerState.cpp` 약 135행)는 여전히 Ability가 실행되지 않은 이유를 `State.Turn.Active` 유무로 추측합니다.
- `FDoEActionTargetData::ActionDie` 기본값이 여전히 1이라 주사위를 고르지 않은 요청이 1번 주사위로 처리됩니다.
- UI 관점의 영향: UI가 항상 주사위를 명시하면 기능상 문제는 없지만, 거부 메시지가 틀릴 수 있습니다. 행동 UI보다 먼저 하는 게 낫습니다.

## 요약: 행동 UI·결과 화면 전에 비어 있는 계약

1. Blueprint에서 요청 만들기: 대상 헥스 setter와 `MakeHandle`이 C++ 전용 **(없음)**
2. 규칙 질의(Build 가능 칸, Inspire 대상, 비용 감당)의 Blueprint 노출 **(없음)** — 위젯을 C++ 베이스로 하면 불필요
3. Golden Age 선택지 교체(#44), Bonus Lap(#42), Free Action과 그 남은 수 복제(#59, #61, #62) **(이슈)**
4. Golden Age 10초 선택 타이머와 그 마감 복제: 스펙(#37)에만 있고 구현 이슈 불명확
5. 점수 항목별 내역: 어디에도 남지 않음 **(없음)** — 결과 화면 범위(#72)에 따라 필요 여부 결정
6. 동점 처리 값(City Completion 수)의 공개 접근 **(없음)**
7. Great Person 변경 이벤트 **(없음)**
8. PIE 시작: `AutoStartPlayerCount`=0, 레벨 없음 — 설정 몇 개로 끝나는 일
9. 거부 사유 정확도와 주사위 미지정 거부 (#32) **(이슈, 미완)**
10. 성공 응답 RPC는 없음 — 복제 상태 변화로 대신한다는 전제를 UI가 받아들일지 #71에서 확인
