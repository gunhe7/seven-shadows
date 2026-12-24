// ---------------------------------------------
// 규칙 / 밸런스 상수 - 수치 조정은 이 파일에서만.
// ---------------------------------------------
// 시작 배치: 매 게임 무작위. 가운데 줄(4행)이 중앙선이고 비어 있다.
// P1은 중앙선 아래 4줄(5~8행), P2는 위 4줄(0~3행)의 36칸 중 무작위 9칸에 놓인다 (state.js randomStartUnits).
const UNITS_PER_SIDE = 12;

export const CONFIG = Object.freeze({
  BOARD_SIZE: 9,
  PILLARS: [], // 고정 장애물 없음 - 장애물은 '장애물 설치' 구슬로만 생긴다
  REALS: 2, // 본체 수. 상대 본체를 모두 처형하면 승리
  TRAPS: 2, // 함정 수. 함정을 처형한 사람은 자기 본체 하나를 잃는다. 함정은 스스로도 남의 힘으로도 움직이지 않는다
  SCAN_UNITS: 3, // 스캔 구슬: 상대 유닛 3기를 골라 그 안의 본체 수를 판독

  // 보드: 9 x 9 벌집(육각 칸). 홀수 행이 반 칸 오른쪽으로 밀려 있다.
  // 매 턴 행동력 2: 말 1칸 이동 = 1 AP, 구슬 뽑기 = DRAW_AP, 원판에 구슬 놓기(교체) = LOAD_AP.
  // 처형: 내 차례에 한 번, EXECUTE_RANGE 칸 이내의 상대 말 하나에게 (AP 없음). 게임 전체에서 EXECUTE_CHANCES 번.
  AP_PER_TURN: 2,
  DRAW_AP: 1, // 구슬 1개 뽑기
  LOAD_AP: 2, // 보유 구슬을 원판 칸에 놓기 (빠진 구슬은 내 덱으로)
  EXECUTE_CHANCES: 4, // 각자 처형 기회 (적중/빗나감 모두 1번씩 씀). 남은 기회 < 상대 남은 본체 수가 되면 패배
  EXECUTE_RANGE: 1, // 내 말에서 이 거리 이내의 상대 말을 처형 (1 = 맞닿은 말만)
  // 공용 원판 7칸: 매 턴 시작 시 시계 방향으로 1칸 회전, 12시에 온 구슬은 그 턴의 플레이어가 사용한다.
  // 칸 수가 홀수라 같은 구슬이 한 바퀴마다 번갈아 양쪽 플레이어에게 간다.
  WHEEL_SLOTS: 7,
  START_RANDOM_CARDS: 1, // 게임 시작 시 무작위 칸에 미리 놓이는 무작위 특수 구슬 수 (누구의 덱에도 속하지 않음)
  HAND_START: 3, // 시작 보유 구슬 =배치 단계에서 모두 원판에 놓는다 (무작위 1 + 3 + 3 = 7칸)
  HAND_MAX: 6,
  WHEEL_SAME_MAX: 2, // 원판 하나에 같은 구슬은 최대 2개까지
  TURN_SECONDS: 30, // 본 게임 한 턴 / 말 배치 제한 시간 (지나면 자동으로 턴 종료)
  QUICK_SECONDS: 10, // 본체 고르기 / 함정 고르기 / 구슬 배치 한 번의 제한 시간

  BOT_WAIT_SECONDS: 60, // 경쟁전에서 이만큼 사람을 못 만나면 AI 가 상대로 나선다 (배치 경기와 골드까지. rank.js 의 botPlays)

  // 구슬 정의는 cards.js CARD_DEFS
  DECK: {
    // 정보 구슬 (상대 본체 추리)
    scan: 2, // 상대 3기 중 본체 수
    lineScan: 3, // 한 줄의 본체 수
    zoneScan: 2, // 칸 하나 + 둘레 ZONE_RADIUS 칸의 본체 수
    sonar: 3, // 내 말에서 가장 가까운 본체까지 거리
    compare: 1, // 상대 2기의 정체가 같은지
    chain: 1, // 상대 1기와 맞닿은 상대 유닛 중 본체 수
    pinpoint: 1, // 상대 1기가 본체인지 함정인지 분신인지
    trapScan: 2, // 칸 하나 + 둘레 TRAP_RADIUS 칸에 함정이 있는지
    // 전술 구슬
    swap: 3,
    remoteSwap: 2,
    shockwave: 2,
    smoke: 4,
    tracker: 2,
    barrier: 3,
    disguise: 2,
    shield: 2,
    march: 2,
  },
  ZONE_RADIUS: 2, // 2칸 반경 = 최대 19칸
  TRAP_RADIUS: 1, // 함정 탐지: 1칸 반경 = 최대 7칸
  MARCH_UNITS: 3, // 행군: 한 번에 옮기는 최대 말 수 (한 칸씩)
  // 지속 시간 (발동 턴 기준 +n 턴까지 유효, 1턴 = 한 플레이어의 차례)
  SMOKE_TURNS: 3, // 쓴 턴 이후 3턴 동안 (턴 번호 기준 = 상대 턴 2번이 끝날 때까지)
  TRACKER_TURNS: 5, // 붙인 턴 이후 5턴 동안 (상대 턴 3번)
  BARRIER_TURNS: 6, // 3라운드
  DISGUISE_TURNS: 3, // 위장: 쓴 턴 이후 3턴 동안
  SHIELD_TURNS: 1, // 보호막: 바로 다음 상대 턴이 끝날 때까지

  PLAYER_NAMES: ['P1', 'P2'],
  // 유닛 이름과 소속만. 위치는 게임마다 START_ROWS 안에서 무작위로 정한다.
  START_UNITS: [
    ...Array.from({ length: UNITS_PER_SIDE }, (_, i) => ({ id: `A${i + 1}`, owner: 0 })),
    ...Array.from({ length: UNITS_PER_SIDE }, (_, i) => ({ id: `B${i + 1}`, owner: 1 })),
  ],
  START_ROWS: [
    [5, 6, 7, 8], // P1: 중앙선 아래
    [0, 1, 2, 3], // P2: 중앙선 위
  ],
});

export const DECK_SIZE = Object.values(CONFIG.DECK).reduce((a, b) => a + b, 0);

// AI 성향 (확률값)
export const AI_TUNING = Object.freeze({
  REAL_SWAP_WHEN_EXPOSED: 0.75,
  BLUFF_SWAP_IS_REAL: 0.5,
  PROBE_CHANCE: 0.5,
  PROBE_MIN: 0.34, // 찔러볼 최소 본체 확률
  LAST_MISS_MIN: 0.5, // 한 번 더 빗나가면 패배(처형 기회 부족)일 때 찌를 최소 확률
  TRAP_FEAR: 0.3, // 함정일 확률을 이만큼 곱해 본체일 확률에서 뺀다 (본체가 하나 남았으면 두 배)
  MASKED: 0.3, // 상대의 연막이나 위장이 걸려 있을 수 있을 때, 결과와 어긋나는 가설을 믿는 정도
  LOAD_CHANCE: 0.9,
  LOADS_PER_TURN: 1, // AI가 한 턴에 원판 교체하는 최대 장수 (교체도 AP를 쓴다)
  LOAD_MIN_GAIN: 2.5, // 교체로 얻는 원판 평가 이득이 이 이상일 때만
  HAND_WEIGHT: 0.3, // 보유 구슬의 가치 (원판 위 구슬 대비)
  DRAW_CHANCE: 0.3,
  DRAW_UNTIL: 2, // 보유 구슬이 이보다 적으면 남는 AP로 뽑는다
  LATE_TURN: 50, // 이 턴 이후 AI는 본체로도 공격하는 등 공격적으로 바뀐다
  THINK_DELAY_MS: 650,
});
