#!/usr/bin/python3
"""The windows of NanoKVM OS Agent on a Linux desktop, in the look of its Windows
setup and in the language and the light or dark colours of the desktop.

  window.py check                         whether this computer can show them
  window.py setup SETUP.SH                what to install; SETUP.SH does the work
  window.py approve FINGERPRINT [--another]   exit code 0: the user allowed it
  window.py opened [ERROR]                the agent runs, or why it does not
  window.py pictures DIRECTORY            every window as a PNG, for a look

Exit code 3: the windows cannot be shown here (no GTK 4, no desktop)."""
import os
import re
import subprocess
import sys
import threading

NOT_SHOWN = 3
NAME = 'NanoKVM OS Agent'
LANGUAGES = ('en', 'ru', 'cs')

# English, Russian, Czech.
TEXTS = {
    'version': ('Version {}', 'Версия {}', 'Verze {}'),
    'versionSame': ('Version {}, installed', 'Версия {}, установлена', 'Verze {}, nainstalována'),
    'versionOther': ('Installed: {}. This setup brings {}', 'Установлена версия {}, здесь {}', 'Nainstalována verze {}, zde je {}'),
    'about': (
        'Connects this computer with the NanoKVM plugged into it over USB. Choose what to install:',
        'Связывает этот компьютер с NanoKVM, подключённым к нему по USB. Выберите, что установить:',
        'Propojí tento počítač s NanoKVM, který je k němu připojen přes USB. Zvolte, co nainstalovat:'),
    'desktop': ('Clipboard, files, terminal and sensors', 'Буфер обмена, файлы, терминал и датчики', 'Schránka, soubory, terminál a senzory'),
    'desktopText': (
        'Starts when you sign in. Each NanoKVM has to be allowed once on this computer.',
        'Запускается при вашем входе. Каждый NanoKVM нужно один раз разрешить на этом компьютере.',
        'Spouští se při vašem přihlášení. Každý NanoKVM je třeba na tomto počítači jednou povolit.'),
    'sensors': ('Sensors before anyone signs in', 'Датчики до входа пользователя', 'Senzory před přihlášením'),
    'sensorsText': (
        'A service of the system that sends the sensors alone, from the start of the computer.',
        'Системная служба, которая передаёт только датчики, с запуска компьютера.',
        'Systémová služba, která posílá jen senzory, od startu počítače.'),
    'console': ('Login over USB serial', 'Вход через последовательный порт USB', 'Přihlášení přes sériový port USB'),
    'consoleText': (
        'A login console in the NanoKVM that works without a desktop and without a network.',
        'Консоль входа в NanoKVM, которая работает без рабочего стола и без сети.',
        'Přihlašovací konzole v NanoKVM, která funguje bez plochy i bez sítě.'),
    'install': ('Install', 'Установить', 'Nainstalovat'),
    'apply': ('Apply', 'Применить', 'Použít'),
    'remove': ('Remove', 'Удалить', 'Odebrat'),
    'close': ('Close', 'Закрыть', 'Zavřít'),
    'working': ('Installing…', 'Установка…', 'Instalace…'),
    'removing': ('Removing…', 'Удаление…', 'Odebírání…'),
    'password': (
        'The system may ask for the administrator\'s password.',
        'Система может спросить пароль администратора.',
        'Systém se může zeptat na heslo správce.'),
    'installed': ('Installed and running', 'Установлено и работает', 'Nainstalováno a běží'),
    'installedText': (
        'In the NanoKVM, open Settings > Computer > NanoKVM OS Agent. When the NanoKVM connects, this computer asks whether to allow it.',
        'На странице NanoKVM откройте Настройки > Компьютер > NanoKVM OS Agent. Когда NanoKVM подключится, этот компьютер спросит, разрешить ли ему доступ.',
        'Na stránce NanoKVM otevřete Nastavení > Počítač > NanoKVM OS Agent. Až se NanoKVM připojí, tento počítač se zeptá, zda mu povolit přístup.'),
    'removed': ('Removed', 'Удалено', 'Odebráno'),
    'removedText': (
        'Nothing of the agent runs on this computer any more.',
        'Программы агента на этом компьютере больше не работают.',
        'Na tomto počítači už nic z agenta neběží.'),
    'failed': ('Something went wrong', 'Не получилось', 'Nepodařilo se'),
    'opened': ('The agent is running', 'Агент работает', 'Agent běží'),
    'openedText': (
        'It starts by itself each time you sign in. What the NanoKVM may use is chosen on its page, in Settings > Computer > NanoKVM OS Agent.',
        'Он сам запускается при каждом вашем входе. Что доступно NanoKVM, выбирают на его странице: Настройки > Компьютер > NanoKVM OS Agent.',
        'Spouští se sám při každém přihlášení. Co smí NanoKVM používat, se volí na jeho stránce: Nastavení > Počítač > NanoKVM OS Agent.'),
    'openFailed': ('The agent did not start', 'Агент не запустился', 'Agent se nespustil'),
    'allowHeading': ('Allow this NanoKVM?', 'Разрешить этот NanoKVM?', 'Povolit tento NanoKVM?'),
    'allowWho': ('It is plugged into this computer over USB', 'Он подключён к этому компьютеру по USB', 'Je připojen k tomuto počítači přes USB'),
    'allowText': (
        'It will be able to use your clipboard, save files, open a terminal with your rights and read the sensors. What it uses is chosen in its settings.',
        'Он сможет пользоваться вашим буфером обмена, сохранять файлы, открывать терминал с вашими правами и читать датчики. Что из этого включено, выбирают в его настройках.',
        'Bude moci používat vaši schránku, ukládat soubory, otevřít terminál s vašimi právy a číst senzory. Co z toho používá, se volí v jeho nastavení.'),
    'fingerprint': ('Fingerprint', 'Отпечаток', 'Otisk'),
    'allowHint': (
        'Allow it only if Settings > Computer > NanoKVM OS Agent on its page shows the same fingerprint.',
        'Разрешайте, только если на его странице в разделе Настройки > Компьютер > NanoKVM OS Agent показан такой же отпечаток.',
        'Povolte ho, jen pokud jeho stránka v Nastavení > Počítač > NanoKVM OS Agent ukazuje stejný otisk.'),
    'another': ('This is not the NanoKVM you allowed before.', 'Это не тот NanoKVM, который вы разрешили раньше.', 'Toto není NanoKVM, který jste povolili dříve.'),
    'allow': ('Allow', 'Разрешить', 'Povolit'),
    'deny': ("Don't allow", 'Не разрешать', 'Nepovolit'),
}

# The colours of the NanoKVM's pages: light, dark.
COLOURS = {
    'page': ('#f5f5f5', '#161618'), 'panel': ('#ffffff', '#202023'), 'footer': ('#ececec', '#111113'),
    'control': ('#ffffff', '#2b2b2f'), 'line': ('#d9d9d9', '#38383d'), 'text': ('#171717', '#f2f2f2'),
    'muted': ('#555555', '#ababb0'), 'accent': ('#047857', '#45e9a0'), 'onaccent': ('#ffffff', '#06281a'),
    'warning': ('#b45309', '#fbbf24'), 'danger': ('#dc2626', '#f87171'),
}
STYLE = '''
window.nk { background: @page; color: @text; font-size: 14px; }
.nk .heading { font-size: 22px; font-weight: 600; }
.nk .muted { color: @muted; }
.nk .small { font-size: 13px; }
.nk .name { font-weight: 600; }
.nk .card { background: @panel; border: 1px solid @line; border-radius: 8px; padding: 13px 16px; box-shadow: none; }
.nk .card.warning { border-color: @warning; color: @warning; font-weight: 600; }
.nk .line { background: @line; min-height: 1px; }
.nk .footer { background: @footer; border-top: 1px solid @line; padding: 16px 24px; }
.nk .code { font-family: monospace; font-size: 20px; }
.nk button { background: @control; color: @text; border: 1px solid @line; border-radius: 6px; box-shadow: none;
  text-shadow: none; min-width: 72px; min-height: 22px; padding: 5px 16px; font-weight: 400; }
.nk button:hover { background: mix(@control, @text, 0.08); }
.nk button.main { background: @accent; color: @onaccent; border-color: @accent; font-weight: 600; }
.nk button.main:hover { background: mix(@accent, @text, 0.12); }
.nk button:disabled { opacity: 0.45; }
.nk button:focus-visible, .nk switch:focus-visible { outline: 2px solid @accent; outline-offset: 2px; }
.nk switch { background: @control; border: 1px solid @muted; border-radius: 12px; min-width: 40px; min-height: 20px; box-shadow: none; }
.nk switch > image { color: transparent; }
.nk switch > slider { background: @muted; border: none; border-radius: 9px; min-width: 14px; min-height: 14px; margin: 3px; box-shadow: none; }
.nk switch:checked { background: @accent; border-color: @accent; }
.nk switch:checked > slider { background: @onaccent; }
.nk progressbar > trough { background: @line; border: none; border-radius: 2px; min-height: 4px; }
.nk progressbar > trough > progress { background: @accent; border: none; border-radius: 2px; min-height: 4px; }
'''


def language():
    """The desktop's language, where there are texts in it."""
    for name in ('LANGUAGE', 'LC_ALL', 'LC_MESSAGES', 'LANG'):
        code = os.environ.get(name, '').split(':')[0][:2].lower()
        if code:
            return code if code in LANGUAGES else 'en'
    return 'en'


def text(key, *values):
    return TEXTS[key][LANGUAGES.index(LANGUAGE)].format(*values)


LANGUAGE = language()

try:
    import gi
    gi.require_version('Gtk', '4.0')
    gi.require_version('Gdk', '4.0')
    gi.require_version('Gsk', '4.0')
    from gi.repository import Gdk, Gio, GLib, Gsk, Gtk
    if not Gtk.init_check() or not Gdk.Display.get_default():
        raise ImportError('no display')
except (ImportError, ValueError) as error:
    print(f'no window here: {error}', file=sys.stderr)
    sys.exit(NOT_SHOWN)


def dark_desktop():
    """Whether the desktop asks for dark colours: its portal, then GTK."""
    try:
        answer = Gio.bus_get_sync(Gio.BusType.SESSION).call_sync(
            'org.freedesktop.portal.Desktop', '/org/freedesktop/portal/desktop', 'org.freedesktop.portal.Settings', 'Read',
            GLib.Variant('(ss)', ('org.freedesktop.appearance', 'color-scheme')), None, Gio.DBusCallFlags.NONE, 1000)
        value = answer.unpack()[0]
        if value in (1, 2):
            return value == 1
    except GLib.Error:
        pass
    settings = Gtk.Settings.get_default()
    return settings.props.gtk_application_prefer_dark_theme or 'dark' in (settings.props.gtk_theme_name or '').lower()


def drawing(size, units, shapes):
    """A picture of lines with round ends: shapes are (colour, width, points)
    in a square of that many units, drawn one over another. GTK draws no lines
    for Python without cairo's module, which is not everywhere."""
    pixels = size * 3
    data = bytearray(pixels * pixels * 4)
    for colour, width, points in shapes:
        rgb = [int(colour[i:i + 2], 16) for i in (1, 3, 5)]
        for y in range(pixels):
            for x in range(pixels):
                px, py = ((x + 0.5) * units / pixels, (y + 0.5) * units / pixels)
                near = min(distance(px, py, a, b) for a, b in zip(points, points[1:]))
                cover = min(1.0, max(0.0, (width / 2 - near) * pixels / units + 0.5))
                if not cover:
                    continue
                at = (y * pixels + x) * 4
                below = data[at + 3] / 255 * (1 - cover)
                alpha = cover + below
                for i in range(3):
                    data[at + i] = round((rgb[i] * cover + data[at + i] * below) / alpha)
                data[at + 3] = round(alpha * 255)
    texture = Gdk.MemoryTexture.new(pixels, pixels, Gdk.MemoryFormat.R8G8B8A8, GLib.Bytes.new(bytes(data)), pixels * 4)
    return Gtk.Image(paintable=texture, pixel_size=size, valign=Gtk.Align.CENTER, accessible_role=Gtk.AccessibleRole.PRESENTATION)


def distance(x, y, a, b):
    """From a point to the line from a to b."""
    dx, dy = b[0] - a[0], b[1] - a[1]
    length = dx * dx + dy * dy
    t = min(1.0, max(0.0, ((x - a[0]) * dx + (y - a[1]) * dy) / length)) if length else 0.0
    return ((x - a[0] - t * dx) ** 2 + (y - a[1] - t * dy) ** 2) ** 0.5


def logo():
    green = COLOURS['accent'][1]
    return drawing(44, 64, [(green, 10, ((25, 8), (5, 28), (25, 48))), (green, 10, ((39, 16), (59, 36), (39, 56))),
                            (green, 6, ((29, 29), (35, 29), (35, 35), (29, 35), (29, 29))), (green, 6, ((29, 32), (35, 32)))])


def mark(good, dark):
    line = COLOURS['onaccent'][dark]
    lines = [((8.5, 14.5), (12.5, 18.5), (20, 10.5))] if good else [((10, 10), (18, 18)), ((18, 10), (10, 18))]
    return drawing(28, 28, [(COLOURS['accent' if good else 'danger'][dark], 28, ((14, 14), (14, 14)))] + [(line, 2.4, points) for points in lines])


class Window(Gtk.Window):
    """One window whose content changes: a heading, a page and buttons."""

    def __init__(self, dark):
        super().__init__(title=NAME, resizable=False, default_width=500)
        self.dark = dark
        self.code = 0
        self.busy = False
        self.pulse = 0
        self.add_css_class('nk')
        style = re.sub(r'@(\w+)', lambda m: COLOURS[m[1]][dark], STYLE)
        provider = Gtk.CssProvider()
        provider.load_from_data(style.encode())
        Gtk.StyleContext.add_provider_for_display(Gdk.Display.get_default(), provider, Gtk.STYLE_PROVIDER_PRIORITY_USER)
        Gtk.Settings.get_default().props.gtk_application_prefer_dark_theme = dark
        self.loop = GLib.MainLoop()
        self.connect('close-request', lambda _window: self.busy or self.loop.quit() or False)
        keys = Gtk.EventControllerKey()
        keys.connect('key-pressed', lambda _keys, key, _code, _state: key == Gdk.KEY_Escape and (self.close() or True))
        self.add_controller(keys)

    def run(self):
        self.present()
        self.loop.run()
        return self.code

    def show_page(self, heading, subheading, content, buttons):
        """buttons: (text, class, function or None to close), from the left;
        the last one has the keyboard."""
        if self.pulse:
            GLib.source_remove(self.pulse)
            self.pulse = 0
        root = Gtk.Box(orientation=Gtk.Orientation.VERTICAL)
        page = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, margin_start=24, margin_end=24, margin_top=20, margin_bottom=24)
        head = Gtk.Box(spacing=14, margin_bottom=18)
        head.append(logo())
        titles = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, valign=Gtk.Align.CENTER)
        titles.append(label(heading, 'heading'))
        titles.append(label(subheading, 'muted'))
        head.append(titles)
        page.append(head)
        for widget in content:
            page.append(widget)
        root.append(page)
        footer = Gtk.Box(spacing=8, halign=Gtk.Align.FILL)
        footer.add_css_class('footer')
        footer.append(Gtk.Box(hexpand=True))
        self.buttons = []
        for name, kind, action in buttons:
            button = Gtk.Button(label=name)
            if kind:
                button.add_css_class(kind)
            button.connect('clicked', lambda _button, action=action: action() if action else self.close())
            footer.append(button)
            self.buttons.append(button)
        root.append(footer)
        self.set_child(root)
        self.buttons[-1].grab_focus()

    # ---- the pages

    def ask(self, fingerprint, another):
        def allow():
            self.code = 0
            self.busy = False
            self.close()

        self.code = 1
        content = [card(label(text('another')), 'warning')] if another else []
        code = label(fingerprint, 'code')
        content += [label(text('allowText'), 'muted', bottom=14), card(column(label(text('fingerprint'), 'muted', 'small'), code)),
                    label(text('allowHint'), 'muted', top=6)]
        self.show_page(text('allowHeading'), text('allowWho'), content,
                       [(text('allow'), 'main', allow), (text('deny'), None, None)])

    def result(self, good, heading, message):
        row = Gtk.Box(spacing=14)
        sign = mark(good, self.dark)
        sign.set_valign(Gtk.Align.START)
        row.append(sign)
        row.append(label(message))
        version = os.environ.get('NANOKVM_SETUP_VERSION', '')
        self.show_page(heading, f'{NAME} {version}'.strip(), [card(row)], [(text('close'), None, None)])

    def opened(self, error):
        self.result(not error, text('openFailed' if error else 'opened'), error or text('openedText'))

    def work(self, step):
        bar = Gtk.ProgressBar(pulse_step=0.04, margin_top=14, margin_bottom=8)
        self.show_page(NAME, text('version', os.environ.get('NANOKVM_SETUP_VERSION', '')),
                       [label(text(step)), bar, label(text('password'), 'muted', 'small', bottom=8)], [(text('close'), None, None)])
        self.buttons[0].set_sensitive(False)
        bar.pulse()
        self.pulse = GLib.timeout_add(40, lambda: bar.pulse() or True)

    def choose(self, setup, version, have):
        """have: part -> what is installed of it, from the setup."""
        parts = ('desktop', 'sensors', 'console')
        installed = [part for part in parts if have.get(part)]
        versions = {have[part] for part in installed if have[part][0].isdigit()}
        subheading = text('version', version)
        if versions:
            other = sorted(versions - {version})
            subheading = text('versionOther', other[0], version) if other else text('versionSame', version)
        switches = {}
        content = [label(text('about'), 'muted', bottom=16)]
        first = {}
        for part in parts:
            switch = Gtk.Switch(active=bool(have.get(part)) or (not installed and part == 'desktop'), valign=Gtk.Align.CENTER)
            switch.update_property([Gtk.AccessibleProperty.LABEL], [text(part)])
            names = column(label(text(part), 'name'), label(text(part + 'Text'), 'muted', 'small'))
            names.set_hexpand(True)
            row = Gtk.Box(spacing=16)
            row.append(names)
            row.append(switch)
            click = Gtk.GestureClick()
            click.connect('released', lambda _click, _count, _x, _y, switch=switch: switch.set_active(not switch.get_active()))
            names.add_controller(click)
            content.append(card(row))
            switches[part] = switch

        def start(step, wanted, heading, message):
            self.busy = True
            self.work(step)

            def run():
                try:
                    done = subprocess.run(['sh', setup, 'set', *wanted], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                          stderr=subprocess.STDOUT, text=True, errors='replace')
                    error = None if done.returncode == 0 else '\n'.join(done.stdout.strip().splitlines()[-4:]) or str(done.returncode)
                except OSError as problem:
                    error = str(problem)
                GLib.idle_add(finish, error)

            def finish(error):
                self.busy = False
                self.code = 1 if error else 0
                self.result(not error, text('failed') if error else text(heading), error or text(message))

            threading.Thread(target=run, daemon=True).start()

        def install():
            start('working', [part for part in parts if switches[part].get_active()], 'installed', 'installedText')

        buttons = [(text('apply' if installed else 'install'), 'main', install)]
        if installed:
            buttons.append((text('remove'), None, lambda: start('removing', [], 'removed', 'removedText')))
        buttons.append((text('close'), None, None))
        self.show_page(NAME, subheading, content, buttons)
        self.buttons[0].grab_focus()

        def changed(*_):
            self.buttons[0].set_sensitive(any(switch.get_active() for switch in switches.values()))
        for switch in switches.values():
            switch.connect('notify::active', changed)


def label(value, *classes, top=0, bottom=0):
    made = Gtk.Label(label=value, wrap=True, xalign=0, margin_top=top, margin_bottom=bottom, natural_wrap_mode=Gtk.NaturalWrapMode.NONE,
                     max_width_chars=1, hexpand=True)
    for name in classes:
        made.add_css_class(name)
    return made


def column(*widgets):
    box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
    for widget in widgets:
        box.append(widget)
    return box


def card(widget, *classes):
    box = Gtk.Box(margin_bottom=8)
    box.append(widget)
    for name in ('card', *classes):
        box.add_css_class(name)
    return box


def installed_parts():
    """What the setup says is installed: its variables NANOKVM_HAVE_*."""
    return {part: os.environ.get('NANOKVM_HAVE_' + part.upper(), '') for part in ('desktop', 'sensors', 'console')}


def save(window, path):
    """The window's content at twice its size."""
    window.present()
    GLib.timeout_add(500, lambda: window.loop.quit() or False)
    window.loop.run()
    child = window.get_child()
    width, height = child.get_width(), child.get_height()
    snapshot = Gtk.Snapshot()
    snapshot.scale(2, 2)
    Gtk.WidgetPaintable.new(window).snapshot(snapshot, width, height)
    renderer = Gsk.CairoRenderer()
    renderer.realize(None)
    renderer.render_texture(snapshot.to_node(), None).save_to_png(path)
    renderer.unrealize()
    window.destroy()


def pictures(directory):
    global LANGUAGE
    os.makedirs(directory, exist_ok=True)
    pages = {
        'install': lambda w: w.choose('', '1.2.0', {}),
        'installed': lambda w: w.choose('', '1.2.0', {'desktop': '1.1.0', 'console': 'installed'}),
        'work': lambda w: w.work('working'),
        'done': lambda w: w.result(True, text('installed'), text('installedText')),
        'failed': lambda w: w.result(False, text('failed'), 'NanoKVM OS Agent: this step needs root: run it as root'),
        'opened': lambda w: w.opened(None),
        'allow': lambda w: w.ask('34:75:0F:98:BD:59:FC:FC', False),
        'another': lambda w: w.ask('34:75:0F:98:BD:59:FC:FC', True),
    }
    os.environ.setdefault('NANOKVM_SETUP_VERSION', '1.2.0')
    for LANGUAGE in LANGUAGES:
        for dark in (False, True):
            for name, page in pages.items():
                window = Window(dark)
                page(window)
                save(window, os.path.join(directory, f"{name}-{LANGUAGE}-{'dark' if dark else 'light'}.png"))


def main(arguments):
    command = arguments[0] if arguments else ''
    if command == 'check':
        return 0
    if command == 'pictures' and len(arguments) == 2:
        pictures(arguments[1])
        return 0
    if command == 'approve' and len(arguments) > 1 and not re.fullmatch(r'[0-9A-F]{2}(:[0-9A-F]{2}){7}', arguments[1]):
        print(f'not a fingerprint: {arguments[1]}', file=sys.stderr)
        return 1
    if command not in ('setup', 'approve', 'opened') or (command != 'opened' and len(arguments) < 2):
        print(__doc__, file=sys.stderr)
        return 2
    GLib.set_prgname('nanokvm-agent')
    window = Window(dark_desktop())
    if command == 'setup':
        window.choose(arguments[1], os.environ.get('NANOKVM_SETUP_VERSION', ''), installed_parts())
    elif command == 'approve':
        window.ask(arguments[1], '--another' in arguments)
    else:
        window.opened(' '.join(arguments[1:]))
    return window.run()


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
