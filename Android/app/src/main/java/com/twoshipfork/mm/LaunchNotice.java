package com.twoshipfork.mm;

/** Launch offers belong to the title screen; an explicitly started download belongs to the user. */
final class LaunchNotice {
    static final int FADE_IN_MS = 220, CHECK_ERROR_MS = 3000;
    enum State { SHOW, HIDE, DISMISS, USER_TRANSFER }
    private boolean ended, menu, transfer;
    void update(boolean menu, boolean end) {
        this.menu = menu;
        ended |= end;
    }
    boolean ended() { return ended; }
    void startTransfer() { transfer = true; }
    State state() {
        if (transfer) return State.USER_TRANSFER;
        if (ended) return State.DISMISS;
        return menu ? State.HIDE : State.SHOW;
    }
}
