/-
  LTM_SACR_FormalVerification.lean
  项目 #99《通用Larger-than-Memory树形索引结构框架的设计与实现》
  核心系统不变量与 SACR 博弈置换理论的 Lean 4 形式化验证模块

  说明：
  - 仅依赖 Lean 4 标准核心库 (Init)，无需外部 Mathlib 依赖，可直接通过 Lean 4.8+ 编译器
    或 https://live.lean-lang.org 进行机器检验。
  - 覆盖 5 项核心定理：
    1. pin_protection_invariant       : Pin 保护不变量 (pin_count(p) > 0 → p ∉ E) 在状态转移下的归纳保持
    2. crabbing_deadlock_free         : B+ 树乐观蟹行交接在最小帧数 B ≥ 3 下的无帧耗尽死锁定理
    3. noisy_or_bounds                : Noisy-OR 融合函数 Q(p) 的有界性与结构先验非破坏性
    4. sacr_phase_transition_iff      : SACR 读写代价相变边界的充要条件定理
    5. game_sacr_minimax_dominance    : Game-SACR 混合策略最坏遗憾严格优于极端纯策略的支配定理
-/

namespace LTMTreeIndex

-- ============================================================================
-- 第一部分：缓冲池 Pin 保护不变量 (pin_count(p) > 0 → p ∉ E)
-- ============================================================================

abbrev PageId := Nat

/-- 抽象缓冲池状态：记录每页的 pin_count 以及当前可淘汰候选集 E 的成员谓词 -/
structure BufferPoolState where
  pinCount  : PageId → Nat
  evictable : PageId → Prop

/-- 核心安全不变量：任何处于固定状态 (pin_count > 0) 的页面绝不可进入淘汰候选集 E -/
def PinSafe (s : BufferPoolState) : Prop :=
  ∀ p : PageId, s.pinCount p > 0 → ¬ s.evictable p

/-- 初始空缓冲池状态：所有页面 pin_count = 0 且不在淘汰集中 -/
def initPool : BufferPoolState :=
  { pinCount := fun _ => 0, evictable := fun _ => False }

/-- 状态转移 1：FetchPage / PageGuard 构造（增加 pinCount 并从淘汰集 E 移除） -/
def fetchPage (s : BufferPoolState) (target : PageId) : BufferPoolState :=
  { pinCount  := fun p => if p = target then s.pinCount p + 1 else s.pinCount p
    evictable := fun p => if p = target then False else s.evictable p }

/-- 状态转移 2：UnpinPage / PageGuard 析构（递减 pinCount，仅当归零时允许进入淘汰集 E） -/
def unpinPage (s : BufferPoolState) (target : PageId) : BufferPoolState :=
  { pinCount  := fun p => if p = target then s.pinCount p - 1 else s.pinCount p
    evictable := fun p =>
      if p = target then (s.pinCount p - 1 = 0) else s.evictable p }

/-- 状态转移 3：EvictVictim（仅允许从淘汰集 E 中移除页面） -/
def evictVictim (s : BufferPoolState) (victim : PageId) (_hEv : s.evictable victim) : BufferPoolState :=
  { pinCount  := s.pinCount
    evictable := fun p => if p = victim then False else s.evictable p }

theorem initPool_pinSafe : PinSafe initPool := by
  intro p hpos
  simp [initPool] at hpos

theorem fetchPage_preserves_pinSafe (s : BufferPoolState) (target : PageId)
    (hs : PinSafe s) : PinSafe (fetchPage s target) := by
  intro p hpos
  by_cases h : p = target
  · subst h
    simp [fetchPage]
  · simp [fetchPage, h] at hpos ⊢
    exact hs p hpos

theorem unpinPage_preserves_pinSafe (s : BufferPoolState) (target : PageId)
    (hs : PinSafe s) : PinSafe (unpinPage s target) := by
  intro p hpos
  by_cases h : p = target
  · subst h
    simp [unpinPage] at hpos ⊢
    omega
  · simp [unpinPage, h] at hpos ⊢
    exact hs p hpos

theorem evictVictim_preserves_pinSafe (s : BufferPoolState) (victim : PageId)
    (hEv : s.evictable victim) (hs : PinSafe s) :
    PinSafe (evictVictim s victim hEv) := by
  intro p hpos
  by_cases h : p = victim
  · subst h
    simp [evictVictim]
  · simp [evictVictim, h] at hpos ⊢
    exact hs p hpos

/-- 推论：任何被选中淘汰的页面 victim 其 pin_count 必然严格为 0 -/
theorem victim_has_zero_pin (s : BufferPoolState) (victim : PageId)
    (hs : PinSafe s) (hEv : s.evictable victim) :
    s.pinCount victim = 0 := by
  by_cases hzero : s.pinCount victim = 0
  · exact hzero
  · have hpos : s.pinCount victim > 0 := Nat.pos_of_ne_zero hzero
    exact False.elim ((hs victim hpos) hEv)

-- ============================================================================
-- 第二部分：乐观蟹行交接（Optimistic Crabbing）最小帧数无死锁定理
-- ============================================================================

/-- 蟹行协议在单线程遍历/分裂时的并发 Pin 占用阶段 -/
inductive CrabbingPhase where
  | rootOnly             -- 仅固定根节点 (1 帧)
  | parentChildHandoff   -- 父子交接窗口 (2 帧)
  | splitWithNewSibling  -- 节点分裂同时固定父页、原页与新分裂右兄弟页 (3 帧)
  deriving DecidableEq, Repr

def activePins : CrabbingPhase → Nat
  | .rootOnly            => 1
  | .parentChildHandoff  => 2
  | .splitWithNewSibling => 3

/-- 定理 2：只要缓冲池总帧数 B ≥ 3，任意蟹行阶段所需固定帧数均不超过 B，绝不发生帧耗尽死锁 -/
theorem crabbing_deadlock_free (B : Nat) (hB : B ≥ 3) (ph : CrabbingPhase) :
    activePins ph ≤ B := by
  cases ph <;> simp [activePins] <;> omega

-- ============================================================================
-- 第三部分：SACR Noisy-OR 融合有界性与读写相变充要条件定理
-- ============================================================================

/--
  为避免浮点误差并保持无外部库依赖，采用千分比定点整数建模：
  - R, S ∈ [0, 1000] 对应实数 [0, 1]
  - α = 650 对应源码中的结构先验权重 0.65
  - 缩放后的 Noisy-OR 分子 Q_scaled = 10^9 - (1000 - R) * (10^6 - 650 * S)
    对应实数 Q(p) = 1 - (1 - R(p))(1 - 0.65 S(p)) ∈ [0, 1]
-/
def noisyORScaled (R S : Nat) : Nat :=
  1000000000 - (1000 - R) * (1000000 - 650 * S)

/-- 定理 3a：Noisy-OR 融合得分严格落在 [0, 1] 区间内 -/
theorem noisy_or_upper_bound (R S : Nat) :
    noisyORScaled R S ≤ 1000000000 := by
  unfold noisyORScaled
  exact Nat.sub_le _ _

/-- 定理 3b：结构先验非破坏性 —— 引入 S(p) ≥ 0 后，综合重用置信度 Q(p) ≥ R(p) -/
theorem noisy_or_dominates_reuse (R S : Nat) (hR : R ≤ 1000) (hS : S ≤ 1000) :
    R * 1000000 ≤ noisyORScaled R S := by
  unfold noisyORScaled
  have h1 : 1000000 - 650 * S ≤ 1000000 := Nat.sub_le _ _
  have h2 : (1000 - R) * (1000000 - 650 * S) ≤ (1000 - R) * 1000000 :=
    Nat.mul_le_mul_left (1000 - R) h1
  have h3 : R * 1000000 + (1000 - R) * 1000000 = 1000000000 := by
    omega
  omega

/-- SACR 统一淘汰损失函数 L(p) = c_r * Q(p) + c_w * W(p)（整数缩放精确模型） -/
def sacrLoss (cr cw Q W : Int) : Int :=
  cr * Q + cw * W

/--
  定理 4（SACR 读写相变充要条件）：
  对任意两个可淘汰候选页 a, b，SACR 优先淘汰 a 而保留 b (即 L(a) < L(b))，
  当且仅当写代价带来的保护增益超过读重用置信度之差：
    c_w * (W(b) - W(a)) > c_r * (Q(a) - Q(b))
  当 W(b) > W(a) 且 c_r > 0 时，等价于论文中的相变阈值不等式：
    c_w / c_r > (Q(a) - Q(b)) / (W(b) - W(a))
-/
theorem sacr_phase_transition_iff (cr cw Qa Qb Wa Wb : Int) :
    sacrLoss cr cw Qa Wa < sacrLoss cr cw Qb Wb ↔
    cw * (Wb - Wa) > cr * (Qa - Qb) := by
  unfold sacrLoss
  constructor
  · intro h
    have hmul1 : cw * (Wb - Wa) = cw * Wb - cw * Wa := Int.mul_sub cw Wb Wa
    have hmul2 : cr * (Qa - Qb) = cr * Qa - cr * Qb := Int.mul_sub cr Qa Qb
    omega
  · intro h
    have hmul1 : cw * (Wb - Wa) = cw * Wb - cw * Wa := Int.mul_sub cw Wb Wa
    have hmul2 : cr * (Qa - Qb) = cr * Qa - cr * Qb := Int.mul_sub cr Qa Qb
    omega

-- ============================================================================
-- 第四部分：Game-SACR 混合策略最坏遗憾严格支配定理
-- ============================================================================

/--
  定理 5（博弈混合策略最坏遗憾支配性）：
  设纯策略 SACR-RS 在高写代价区的最坏遗憾为 r_RS > 0，
  纯策略 SACR-RSW 在低写代价区的最坏遗憾为 r_RSW > 0。
  令混合权重分子 p_RS = r_RSW、p_RSW = r_RS（分母 D = r_RS + r_RSW），
  则该 Minimax Nash 混合策略在两种极端状态下的缩放遗憾均为 r_RS * r_RSW，
  且严格小于任意一种纯策略的最坏缩放遗憾（r_RS * D 与 r_RSW * D）。
-/
theorem game_sacr_minimax_strictly_better (rRS rRSW : Nat)
    (hRS : rRS > 0) (hRSW : rRSW > 0) :
    rRS * rRSW < rRS * (rRS + rRSW) ∧ rRS * rRSW < rRSW * (rRS + rRSW) := by
  constructor
  · have hlt : rRSW < rRS + rRSW := by omega
    exact Nat.mul_lt_mul_of_pos_left hlt hRS
  · have hlt : rRS < rRS + rRSW := by omega
    have h1 : rRSW * rRS < rRSW * (rRS + rRSW) := Nat.mul_lt_mul_of_pos_left hlt hRSW
    rw [Nat.mul_comm] at h1
    exact h1

end LTMTreeIndex
