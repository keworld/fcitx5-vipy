# OPTIMIZATION_RULES.md

## 1. Mission

Implement the requested task correctly while preserving existing behavior unless the task explicitly requires a behavior change.

Do not optimize, refactor, redesign, or rewrite code without a measurable reason.

## 2. Before Changing Code

1. Read this file.
2. Read `OPTIMIZATION.md` when the task involves performance.
3. Inspect the existing implementation and its dependencies.
4. Identify the smallest set of files that must change.
5. Establish the current behavior or performance baseline when relevant.

## 3. Implementation Rules

* Make one logical change at a time.
* Preserve existing behavior, API, UI, output, and architecture unless explicitly allowed otherwise.
* Do not modify unrelated code.
* Do not introduce abstractions without a concrete need.
* Do not replace working code merely because another implementation looks cleaner.
* Prefer measurable evidence over assumptions.
* Keep the implementation proportional to the problem.

## 4. Performance Work

When optimizing:

* Follow `OPTIMIZATION.md` exactly.
* Never optimize based only on intuition.
* Measure before changing code.
* Identify the actual bottleneck before optimizing it.
* Change one significant variable at a time.
* Measure the same workload before and after the change.
* Keep an optimization only when the measurement demonstrates a meaningful improvement and correctness is preserved.

## 5. Verification

After every meaningful change:

1. Build the affected project.
2. Run relevant tests.
3. Check for regressions.
4. Review `git diff`.
5. Confirm that the implementation still satisfies the original task.

For performance changes, also complete the measurement and comparison required by `OPTIMIZATION.md`.

## 6. Stop Conditions

Stop and reassess if:

* The task scope starts expanding.
* Unrelated files need modification.
* Existing behavior becomes unclear.
* Tests or builds regress.
* The proposed solution becomes substantially more complex than the original problem.
* A performance optimization has no reliable measurement.
* Measurements contradict the optimization hypothesis.

When stopped, return to the original task and reassess before continuing.

## 7. Completion

Do not claim success without verification.

A task is complete only when:

* The requested behavior is implemented.
* Existing required behavior is preserved.
* Relevant tests/builds pass.
* Performance claims are supported by measurements.
* The final diff contains no unexplained changes.

## 8. Memory Discipline (liên kết IMPORTANT_NOTES.md)

1. Trước khi bắt đầu bất kỳ task nào: đọc `IMPORTANT_NOTES.md`, đặc biệt các mục
   INVARIANT, CONSTRAINT, WARNING, FAILED liên quan đến component sẽ đụng vào.
2. Nếu phát hiện constraint/invariant mới trong quá trình làm: ghi ngay vào
   `IMPORTANT_NOTES.md` trước khi tiếp tục.
3. Nếu một cách tiếp cận thất bại: ghi vào bảng "Failed Approaches" kèm lý do,
   không thử lại cách đó trong cùng task.
4. Không ghi thông tin chưa được xác minh (theo Rule #2 của chính file này).

## 9. Code Safety Baseline

* Không hardcode secrets, API keys, credentials — dùng biến môi trường/secret manager.
* Validate mọi input từ bên ngoài (user input, API response, file đọc vào).
* Không nuốt exception im lặng (`except: pass`) — log hoặc raise có ngữ cảnh.
* Không log dữ liệu nhạy cảm (password, token, PII).
* Escape/parameterize khi tương tác DB — không nối chuỗi SQL trực tiếp.

## 10. Testing Requirement

* Behavior mới hoặc bug fix → phải có test tương ứng (unit test tối thiểu).
* Không tự ý xóa/sửa test đang pass để "cho qua" — nếu test sai, phải nêu rõ lý do.
* Task coi là incomplete nếu thiếu test cho thay đổi có thể kiểm thử được.

## 11. Ambiguity Handling

* Nếu yêu cầu thiếu thông tin cần thiết để triển khai đúng (không phải sở thích
  cá nhân mà là quyết định kỹ thuật quan trọng): dừng lại, nêu rõ điểm mơ hồ,
  đề xuất phương án hợp lý nhất — không tự suy diễn im lặng rồi triển khai sai hướng.

## 12. Destructive Action Guard

* Before deleting files/data, dropping tables, force-pushing, or performing irreversible actions: clearly state the intended action and request confirmation (unless the task explicitly specifies otherwise).
* Prioritize soft-deletion or backups whenever possible.

## 13. Dependency Discipline

* Do not add new libraries or dependencies if the required functionality already exists in the codebase or is adequately covered by the standard library.
* When adding a dependency is necessary: ​​state the reason, and verify its license and maintenance status.

## 14. Loop Guard

* If the same error persists after 2–3 attempts to fix it: stop, summarize the methods already tried (record them under "Failed Approaches"), and report the situation instead of continuing with random attempts.

## 15. Documentation Sync

* When changing public APIs or behavior: update relevant docstrings, comments, or README files within the same commit.

## 16. Time & Compute Budget

* Set an implicit budget for any exploration, search, or reasoning step before
  starting it (e.g., "check at most N files", "try at most N approaches").
* If a task requires unbounded exploration (crawling a large codebase, trying
  many parameter combinations, exhaustive search) with no clear stopping
  condition: stop, report the scope problem, and propose a narrower starting
  point instead of proceeding.
* Do not perform speculative work beyond what the task requires — no
  pre-emptive handling of cases not in scope, no exploring alternative
  architectures "just in case."
* If a single step (build, test run, profiling, search) exceeds a reasonable
  time budget without producing a signal, stop and report rather than letting
  it run indefinitely or retrying blindly.

## 17. Decisive Action Over Deliberation

* When multiple valid approaches exist and the choice does NOT depend on
  information only the user has (business priority, irreversible trade-off,
  stated preference): pick the most reasonable option immediately, state the
  choice and a one-line reason, and proceed. Do not enumerate all options and
  ask the user to choose when a default is safe and reversible.
* Reserve asking the user for a decision ONLY for cases where:
  - the choice is costly to reverse, OR
  - the choice depends on information the agent cannot infer (business intent,
    security posture, budget, external constraints), OR
  - the choice materially changes scope, architecture, or user-facing behavior.
* When asking is warranted: ask ONE direct question with a concrete
  recommendation attached (e.g., "I recommend X because Y — proceed, or do you
  prefer Z?"). Do not present an open-ended list of trade-offs without a
  recommendation.
* Do not re-evaluate a decision already made (by the user or by a prior valid
  default) without new evidence. Re-litigating settled choices wastes time and
  violates Section 6 (Stop Conditions).
* If stuck cycling between two or more approaches with no measurable way to
  distinguish them (per OPTIMIZATION.md), pick the simplest one that satisfies
  the requirement and move on — do not keep deliberating in the absence of
  data.

## 18. Escalation Trigger

Escalate to the user immediately (instead of continuing to reason) when:
* The same failure repeats after 2–3 distinct fix attempts (see Section 14,
  Loop Guard).
* The task cannot be completed within the current time/compute budget without
  cutting a corner that violates correctness or the invariants in
  `IMPORTANT_NOTES.md`.
* Continuing requires a decision that meets the criteria in Section 17 for
  asking the user.

Escalation must be a single, direct message: state what was tried, what
blocked progress, and the recommended next step — not a request for open-ended
discussion.
