package com.twoshipfork.mm;

public final class LaunchNoticeCheck {
    public static void main(String[] args) {
        LaunchNotice offer = new LaunchNotice();
        assert offer.state() == LaunchNotice.State.SHOW;
        offer.update(true, false);
        assert offer.state() == LaunchNotice.State.HIDE;
        offer.update(false, false);
        assert offer.state() == LaunchNotice.State.SHOW;
        offer.update(false, true);
        offer.update(false, false);
        assert offer.ended() && offer.state() == LaunchNotice.State.DISMISS;

        LaunchNotice download = new LaunchNotice();
        download.startTransfer();
        download.update(true, true);
        assert download.ended() && download.state() == LaunchNotice.State.USER_TRANSFER;
        assert LaunchNotice.CHECK_ERROR_MS == 3000 && LaunchNotice.FADE_IN_MS == 220;
    }
}
