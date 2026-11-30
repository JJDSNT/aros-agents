# Native environment anatomy

Preliminary source inspection of AROS (default branch, not a pinned revision or exhaustive audit):
- [PutMsg](https://github.com/aros-development-team/AROS/blob/master/rom/exec/putmsg.c): shared-memory messages, not copies; ownership and reply lifetime matter.
- [FindPort](https://github.com/aros-development-team/AROS/blob/master/rom/exec/findport.c): name lookup returns a pointer, not a lifetime lease or authority.
- [NewAddTask](https://github.com/aros-development-team/AROS/blob/master/rom/exec/newaddtask.c): explicitly private; applications are directed to NewCreateTaskA. [RemTask](https://github.com/aros-development-team/AROS/blob/master/rom/exec/remtask.c) reclaims task resources, not arbitrary agent state.
- [CreateNewProc](https://github.com/aros-development-team/AROS/blob/master/rom/dos/createnewproc.c): DOS process hosting candidate.
- [StartNotify](https://github.com/aros-development-team/AROS/blob/master/rom/dos/startnotify.c) and [EndNotify](https://github.com/aros-development-team/AROS/blob/master/rom/dos/endnotify.c): filesystem notification requests and outstanding message cleanup.
- [ModifyIDCMP](https://github.com/aros-development-team/AROS/blob/master/rom/intuition/modifyidcmp.c): window-specific events and port ownership rules; not a global observation API.
- [LockIBase](https://github.com/aros-development-team/AROS/blob/master/rom/intuition/lockibase.c): short-lived access, no inference or blocking work under lock.
- [CxBroker](https://github.com/aros-development-team/AROS/blob/master/workbench/libs/commodities/cxbroker.c): broker registration and input handler setup.
- [AddAppWindowA](https://github.com/aros-development-team/AROS/blob/master/workbench/libs/workbench/addappwindowa.c): icon-drop messages, candidate explicit user intent input.
- [AddClass](https://github.com/aros-development-team/AROS/blob/master/rom/intuition/addclass.c): public/private class precedent; duplicate names are not protected.

Investigate task.resource, application.library, Workbench, ARexx, CAMD, DNS-SD and timer.device further. Some attempted application and commodities paths returned 404; no conclusions from those files. Reuse native mechanisms rather than duplicate schedulers or IPC. Validate teardown, SMP/non-SMP behavior and footprint before choosing adapters.
