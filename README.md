# Pay

Payment QR codes on your Pebble, built for the **Pebble Steel** (also runs on the Pebble Time and Pebble 2).

Save up to 8 payment QR codes in the Pebble phone app: Lightning addresses and LNURLs, Venmo, Cash App or any payment
link. Open Pay on your watch and hold it up so someone can scan it to pay you.

- The **first code** shows when Pay opens; **UP / DOWN** move through the rest.
- **SELECT** switches between the QR code and its text, to read it out or check it.
- The backlight stays on while Pay is open, so the code scans easily.
- The codes are kept on the watch: Pay works without your phone nearby.
- The QR codes are drawn on the watch itself, as large as the screen allows.

## Settings

Open Pay's settings in the Pebble phone app. For each code pick a **type**, an optional **label** (shown on the watch)
and the **value**:

| Type      | Value                                   | QR code holds                       |
|-----------|-----------------------------------------|-------------------------------------|
| Lightning | `you@domain.com`, `LNURL1…` or an invoice | `lightning:…`                     |
| Venmo     | your username                           | `https://venmo.com/u/username`      |
| Cash App  | your `$cashtag`                         | `https://cash.app/$cashtag`         |
| Other URL | any payment link                        | the link as typed                   |

Move codes up and down to set their order, then tap **Save**.

### Import and export

- **Import image** reads the QR code in a PNG, JPG or JPEG picture (a screenshot of your Venmo or Cash App code, a
  Lightning QR) and adds it as a new code, with its type worked out for you. Several images can be picked at once.
- **Export image** (on each code) or **Export all** saves your codes as a PNG, JPG or JPEG image, black on white with
  the label under each code. Pick the format under *Image format*. If the Pebble app doesn't download it, press and
  hold the image to save it, or tap **Share**.

Import and export load small QR libraries from jsDelivr the first time they're used
([qrcode-generator](https://github.com/kazuhikoarase/qrcode-generator) and [jsQR](https://github.com/cozmo/jsQR), both
MIT); the rest of the settings page works offline. Phones whose browser reads QR codes itself use that instead of jsQR.

## Building

```sh
pebble build                     # build/pay.pbw
pebble install --emulator aplite # try it in the Pebble Steel emulator
PAY_DEMO=1 pebble build          # sample codes built in, touring the screens (for screenshots)
```

Every push to `main` builds Pay in GitHub Actions and puts emulator screenshots on the `screens` branch.

## Credits

QR codes on the watch are made with [Project Nayuki's QR Code generator](https://www.nayuki.io/page/qr-code-generator-library)
(`src/c/qrcodegen.c`, MIT licence). Pay itself is GPL-3.0 (see `LICENSE`).
