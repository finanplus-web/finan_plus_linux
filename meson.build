# Finan+ — Copyright (C) 2026 Juscelino Be
# SPDX-License-Identifier: GPL-3.0-or-later
project('finan-plus', 'c',
  version: '1.6.0',
  license: 'GPL-3.0-or-later',
  meson_version: '>= 0.63',
  default_options: ['c_std=gnu11', 'warning_level=2', 'buildtype=release', 'b_ndebug=if-release'])

cc = meson.get_compiler('c')
add_project_arguments(
  cc.get_supported_arguments([
    '-Wno-unused-parameter', '-Wno-missing-field-initializers', '-Wformat=2', '-Wformat-security',
    '-Werror=implicit-function-declaration', '-Werror=format-security', '-fstack-protector-strong',
    '-fno-strict-aliasing', '-fno-math-errno', '-fno-trapping-math', '-D_FORTIFY_SOURCE=2']),
  '-DAPP_VERSION="@0@"'.format(meson.project_version()),
  '-DGLIB_VERSION_MIN_REQUIRED=GLIB_VERSION_2_76',
  language: 'c')
add_project_link_arguments(cc.get_supported_link_arguments(['-Wl,-z,relro', '-Wl,-z,now', '-Wl,--as-needed']), language: 'c')

glib = dependency('glib-2.0', version: '>= 2.76')
gio = dependency('gio-2.0')
json = dependency('json-glib-1.0')
sodium = dependency('libsodium')
crypto = dependency('libcrypto', version: '>= 3.0')
secret = dependency('libsecret-1')
# ler fatura em PDF (FATURAS.md): só o texto, no próprio computador
poppler = dependency('poppler-glib', version: '>= 22.02')
gtk = dependency('gtk4', version: '>= 4.12')
adw = dependency('libadwaita-1', version: '>= 1.5')
m = cc.find_library('m')

gnome = import('gnome')
resources = gnome.compile_resources('finan-resources', 'data/finan-plus.gresource.xml',
  source_dir: 'data', c_name: 'finan')

core_src = files(
  'src/core/date.c', 'src/core/model.c', 'src/core/money.c', 'src/core/finance.c', 'src/core/ops.c',
  'src/core/backup.c', 'src/core/assist_text.c', 'src/core/assist_dict.c', 'src/core/assist_categorizer.c',
  'src/core/assist_insights.c', 'src/core/assist_ask.c', 'src/core/report.c', 'src/core/store.c', 'src/core/prefs.c',
  'src/core/period.c', 'src/core/simulator.c', 'src/core/bill.c', 'src/core/billpdf.c', 'src/core/features.c', 'src/core/donation.c', 'src/core/debts.c', 'src/core/goals.c', 'src/core/shared.c', 'src/core/backup_crypto.c', 'src/core/autobackup.c')

# núcleo sem interface (testado separadamente)
core_lib = static_library('financore', core_src,
  include_directories: include_directories('src'),
  dependencies: [glib, gio, json, sodium, secret, poppler, crypto, m])
core_dep = declare_dependency(link_with: core_lib, include_directories: include_directories('src'),
  dependencies: [glib, gio, json, sodium, secret, poppler, crypto, m])

ui_src = files(
  'src/main.c', 'src/ui/window.c', 'src/ui/theme.c', 'src/ui/ground.c', 'src/ui/categories.c', 'src/ui/widgets.c', 'src/ui/page_home.c',
  'src/ui/page_moves.c', 'src/ui/page_money.c', 'src/ui/page_calendar.c', 'src/ui/simulator.c', 'src/ui/page_reports.c', 'src/ui/page_assist.c', 'src/ui/page_settings.c',
  'src/ui/editors.c', 'src/ui/goals_ui.c', 'src/ui/lock.c', 'src/ui/data.c', 'src/ui/notify.c', 'src/ui/misc.c', 'src/ui/pdf.c',
  'src/ui/pdf_render.c', 'src/ui/draw.c', 'src/ui/shared_receipt.c', 'src/ui/billsheet.c', 'src/ui/charts.c')

executable('finan-plus', ui_src, resources,
  dependencies: [core_dep, gtk, adw],
  install: true)

# ---------------------------------------------------------------- arquivos do sistema
datadir = get_option('datadir')
install_data('data/com.finanplus.FinanPlus.desktop', install_dir: datadir / 'applications')
install_data('data/com.finanplus.FinanPlus.metainfo.xml', install_dir: datadir / 'metainfo')
foreach s : ['16', '32', '48', '64', '128', '192', '256', '512']
  install_data('data/icons/app/@0@.png'.format(s),
    install_dir: datadir / 'icons/hicolor/@0@x@0@/apps'.format(s),
    rename: 'com.finanplus.FinanPlus.png')
endforeach
install_data('data/icons/app/com.finanplus.FinanPlus.svg', install_dir: datadir / 'icons/hicolor/scalable/apps')
install_data('data/icons/app/com.finanplus.FinanPlus-symbolic.svg', install_dir: datadir / 'icons/hicolor/symbolic/apps')
install_data('data/dicionario.txt', install_dir: datadir / 'finan-plus')
install_data('LICENSE', 'README.md', 'docs/recursos/FUNCIONALIDADES.md', 'docs/recursos/ASSISTENTE.md', 'docs/recursos/RECORRENCIAS.md', 'docs/recursos/FATURAS.md', 'CHANGELOG.md', install_dir: datadir / 'doc/finan-plus')
install_data('third_party/phosphor/LICENSE', install_dir: datadir / 'doc/finan-plus', rename: 'LICENSE-icones-MIT')
install_man('data/finan-plus.1')

# ---------------------------------------------------------------- testes
test_core = executable('test-core', 'tests/test_core.c',
  dependencies: [core_dep],
  c_args: ['-DDICT_PATH="@0@"'.format(meson.current_source_dir() / 'data/dicionario.txt')])
test('núcleo (casos do app Android)', test_core, env: ['FINAN_PLUS_NO_KEYRING=1'])
test_period = executable('test-period', 'tests/test_period.c', dependencies: [core_dep])
test('período, calendário e simulador (casos do Android 1.4.0)', test_period, env: ['FINAN_PLUS_NO_KEYRING=1'])
test_goals = executable('test-goals', 'tests/test_goals.c', dependencies: [core_dep])
test('metas mês a mês, simulações, antecipação e conta isolada (casos do Android 1.24)', test_goals, env: ['FINAN_PLUS_NO_KEYRING=1'])
test_autobackup = executable('test-autobackup', 'tests/test_autobackup.c', dependencies: [core_dep],
  c_args: ['-DBACKUP_FIXTURES="@0@"'.format(meson.current_source_dir() / 'tests/fixtures/backup')])
test('backup criptografado e automático (formato do Android 1.7)', test_autobackup, env: ['FINAN_PLUS_NO_KEYRING=1'])
test_store = executable('test-store', 'tests/test_store.c', dependencies: [core_dep])
test('armazenamento e PIN', test_store, env: ['FINAN_PLUS_NO_KEYRING=1'])
test_bill = executable('test-bill', 'tests/test_bill.c', dependencies: [core_dep],
  c_args: ['-DFIXTURES="@0@"'.format(meson.current_source_dir() / 'tests/fixtures/faturas')])
test('ler fatura ou boleto (casos do Android e da web)', test_bill, env: ['FINAN_PLUS_NO_KEYRING=1'])
test_pdf = executable('test-pdf', 'tests/test_pdf.c', 'src/ui/pdf_render.c', 'src/ui/draw.c', 'src/ui/shared_receipt.c', 'src/ui/theme.c',
  'src/ui/ground.c', 'src/ui/categories.c', resources,
  dependencies: [core_dep, gtk, adw])
test('relatório em PDF', test_pdf)

# ferramenta de desenvolvimento (não instalada): importa um JSON para o armazenamento criptografado
executable('import-json', 'tools/import-json.c', dependencies: [core_dep], install: false)
