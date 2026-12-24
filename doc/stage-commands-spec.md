# Stage commands queued while commands are carried out

Each frame the framework carries out the stage commands queued during the frame (push, pop,
replace, replace all, quit). A command can queue another one while it is carried out: a POP
resumes the stage below, and that stage's `resume()` may start the next screen; a REPLACEALL
tears down every stage, and their teardown may queue commands.

- Such commands are carried out in the same pass, after the ones already queued. This is how the
  framework worked while it walked its `std::list` of commands directly (appended entries are
  visited by a list walk).
- Commit 240bb71f (upstream too) made the loop walk a copy, to guard against iterator
  invalidation that a `std::list` append does not cause. Commands queued during the pass were
  then dropped. The skirmish screen depends on them: closing its equip screen resumes the
  skirmish, which queues the battle briefing, so the battle never started.
- Fixed: `Framework::processStageCommands()` takes each command off the front of the list until
  it is empty, so commands queued meanwhile run in the same pass and clearing the stage stack
  stays safe. A QUIT drops whatever is left.

Test: tests/test_og_stage_commands.cpp.
