# Submission checklist

The software source, local game, hard bot, optional TCP/thread bonus, tests, technical report, slides, and Alpine VM instructions are included.

## Before giving the project to the instructor

- [ ] Add both students' real names/IDs to the report; describe each person's actual work and Git commits.
- [ ] Push the project to the team's GitHub repository using meaningful commits from both students.
- [ ] Install Alpine in a VM, rebuild using the VM's compiler, and prove that it starts directly in the game on tty1 without a login prompt.
- [ ] Run `make test`, `make valgrind`, and `make gdb-check` in Alpine. Save the real outputs and explain bugs identified and fixed.
- [ ] If claiming the networking bonus, demonstrate play across **two separate** machines/VMs, with the receiver thread and mutex/condition-variable synchronization.
- [ ] Insert actual VM and debugger screenshots into the report/presentation as appropriate.
- [ ] Rehearse the game demo. Both students should be able to explain every module, the bot search and complexity.
- [ ] Confirm submission dates and file requirements on Moodle, including the Sprint 2 final report and PowerPoint.
- [ ] Rename the archive using your actual group name: `group-name.DotsAndBoxes.zip` (or `.rar`) and upload it to Moodle.

## Commands

```sh
make clean
make
make test
make sanitize
make valgrind
make gdb-check
./dots
./dots --self-play 50
```

The last two debugging targets require GDB and Valgrind installed on the executing Linux system. The project was tested in the development container, but an Alpine VM is unavailable in this workspace; do not claim that the VM requirement was verified until you run the real demonstration.
