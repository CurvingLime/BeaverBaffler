# Setting up Notehub

Notehub (<https://notehub.io>) is the website where the Beaver Baffler's readings arrive. The Notecard on our board sends each reading over cellular to Notehub. From there, Notehub can pass it on to a dashboard or send alerts.

Before the Notecard can send anything, Notehub needs a **project** for it to send to. This page shows how to make one and connect the board to it. You only do this once for the whole team.

**You will need:**

- An adult's email address for the Notehub account (usually the coach's)
- A computer with the Beaver Baffler code (see [arduino-ide.md](arduino-ide.md))
- The Notecarrier CX board with the Notecard and antenna attached

## 1. Make a Notehub account

1. Go to <https://notehub.io/sign-up>. If the team already has an account, sign in at <https://notehub.io/sign-in> instead.
2. Use the coach's or a parent's email address. The account owns the project, so it should belong to an adult who will be around all season.

Notehub is free for a project our size.

## 2. Create the project

1. On the Notehub dashboard, click **Create Project**.
2. **Project name:** `Beaver Baffler`. This is just a label for people to read.
3. **ProductUID:** `beaverbaffler` (that's what our team used). This is the name the Notecard uses to find the project, so type it carefully.
4. Click **Create**.

Notehub puts a **prefix** in front of the ProductUID, made from the account's email address. The full ProductUID looks something like this:

```
com.gmail.someone:beaverbaffler
```

**Why the prefix?** Every ProductUID in the world has to be different, and lots of people might want `beaverbaffler`. Adding the email part makes ours unique.

## 3. Copy the ProductUID

1. Open the project and look for **ProductUID** on the project's page or under **Settings**.
2. Copy the **whole** thing, prefix included (`com.gmail.someone:beaverbaffler`, not just `beaverbaffler`).

The most common mistake is copying only the part after the colon. Then the Notecard can't find the project.

## 4. Put it in `config.h`

If you haven't made `config.h` yet, do that first: step 5 of [arduino-ide.md](arduino-ide.md#5-make-your-configh-main-program-only), or step 3 of [developer-setup.md](developer-setup.md#3-make-your-config-file).

In `config.h`, paste the ProductUID between the quotes:

```c
#define PRODUCT_UID "com.gmail.someone:beaverbaffler"
```

**Never put the real ProductUID in `config.example.h`, and never commit `config.h`.** The ProductUID contains part of an email address, and our code is public on GitHub. The `.gitignore` file keeps `config.h` out of git for you.

## 5. Connect the board

There's no "add device" button in Notehub. The Notecard joins the project **by itself** the first time it connects with our ProductUID.

1. In `config.h`, use the bench settings: `USE_PERIODIC_SYNC false`, `USE_DEEP_SLEEP false`, `SAMPLE_INTERVAL_MIN 1` and `SYNC_INTERVAL_MIN 5`. (The file starts with the settings for the dam.)
2. Make sure the cellular antenna is attached.
3. Verify and upload the main program (`beaver_baffler.ino`).
4. Open the Serial Monitor at 115200 baud. You should **not** see any line starting with `!!`.

When the program starts, it sends the Notecard a `hub.set` request with our ProductUID. The Notecard remembers it, connects over cellular and finds the project.

The first connection can take a few minutes, especially somewhere with a weak cell signal.

## 6. Check that it worked

In Notehub, open the Beaver Baffler project:

1. **Devices** page: our Notecard should be listed. Its name starts with `dev:` followed by a long number.
2. **Events** page: wait about 5 minutes (one `SYNC_INTERVAL_MIN`). You should see `data.qo` events. Click one to see the reading: `level_cm`, `dist_cm`, `temp_c` and `vbat`.

You may also see events whose names start with `_`, like `_session.qo`. Notehub creates those itself to show when the Notecard connected. That's normal.

This is bench test #4 in [testing-and-install.md](testing-and-install.md).

## 7. Add your teammates (optional)

The account owner can let other people see the project without sharing the password:

1. In the project, go to **Settings → Members**.
2. Click **Invite members**.
3. Enter their email address and pick a role:
   - **Viewer:** can look at devices and events, but can't change anything. Good for most students and for the city.
   - **Developer:** can change some settings. Good for the student running the cloud side.
   - **Owner:** can do everything. Keep this to the coach.

Each person gets an email and makes their own free Notehub account.

## Troubleshooting

| What you see | What's wrong | Fix |
| --- | --- | --- |
| Serial Monitor says `!! PRODUCT_UID is empty in config.h` | The ProductUID wasn't filled in | Do step 4, then upload again |
| Serial Monitor says `!! hub.set failed` | The board can't talk to the Notecard | Check that the Notecard is pushed all the way into its socket and screwed down |
| No device in Notehub after 10 minutes | Wrong ProductUID, or no cell signal | Check the ProductUID matches exactly, prefix included. Check the antenna. Try near a window |
| Device is listed, but no `data.qo` events | The Notecard hasn't uploaded yet | Wait for one `SYNC_INTERVAL_MIN`. Check that `SAMPLE_INTERVAL_MIN` is small (like `1`) on the bench |
| Device shows up in a different project | Someone used another team's or an old ProductUID | Fix `PRODUCT_UID` in `config.h` and upload again. Then check the **Devices** page of our project |

### Asking the Notecard directly

If you're stuck, you can ask the Notecard what it's doing (see "Talking to the Notecard directly" in [arduino-ide.md](arduino-ide.md#talking-to-the-notecard-directly-optional)):

1. Set the DIP switch to `NC` and open <https://dev.blues.io/terminal> in Chrome.
2. Send `{"req":"hub.get"}`. The `product` in the answer should be our full ProductUID.
3. Send `{"req":"hub.sync"}`, then `{"req":"hub.sync.status"}` a few times. If the status says **"no project was found"**, the ProductUID has a typo.
4. Set the DIP switch back to `HST` before you upload again.

## What's next

Once readings arrive in Notehub, the next steps are sending them to a dashboard and setting up alerts. See "Cloud setup" in [software.md](software.md#cloud-setup).

## More help

- Blues Notehub walkthrough: <https://dev.blues.io/notehub/notehub-walkthrough/>
- Blues quickstart for the Notecarrier CX: <https://dev.blues.io/quickstart/notecard-quickstart/notecard-and-notecarrier-cx/>
