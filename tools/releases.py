"""releases - the official releases that the language packs are made from.

A pack takes its text from an ordered list of releases: the first one that
translates the English text of a place gives it. Not every release has all
of Complete's text, and the rows of its files can mean something else than
Complete's, so a release is read beside the English edition it translates:

    English edition      the release        Complete
    row 1  Long Live...  Lunga vita...      row 1  Section heading
    row 2  Good to...    Buono a...         row 2  Long Live...
                            |                          |
                            +--- the same English -----+

Only a text whose English is the same in both is taken; the spelling of a word
may differ, as the Chronicles write armour and artefact. A release with the
rows of Complete itself (the GOG releases, the Czech one) needs no other
edition.

The folders are those of a private collection of the original data, given
by --releases; docs/localization.md names each release and where its files
come from. Nothing of them is in this repository.
"""
import collections

# label: how coverage.tsv and the report name it.
# english: the folders of the English editions it translates; the first whose
#   file has as many rows is the counterpart of that file.
# programs: its program, and the English one it was made from, or None for
#   Complete's. No program: it is encrypted by its copy protection.
Release = collections.namedtuple('Release', 'folder label codepage english programs')

VERSIONS = '../versions/'

RELEASES = {name: Release(*fields) for name, fields in {
    'ru': ('gog-russian-28740', 'the GOG Heroes of Might and Magic 3 Complete installer (Russian)',
           1251, (), ('gog-russian-28740', None)),
    'pl': ('gog-polish-28740', 'the GOG Heroes of Might and Magic 3 Complete installer (Polish)',
           1250, (), ('gog-polish-28740', None)),
    'fr': ('gog-french-28740', 'the GOG Heroes of Might and Magic 3 Complete installer (French)',
           1252, (), ('gog-french-28740', None)),
    'zh-tw': ('sod-cht-2001', 'the Traditional Chinese Shadow of Death 3.2 (April 2001)',
              950, (), None),
    'zh-cn': ('sod-chs-2000', 'the Simplified Chinese Shadow of Death 3.1 (July 2000)',
              936, (), ('sod-chs-2000', None)),
    # Its program has the messages in English.
    'zh-cn-chronicles': ('chronicles-chs-2001/warlords',
                         'the Simplified Chinese Heroes Chronicles: Warlords of the Wasteland (May 2001)',
                         936, ('chronicles-warlords-eu-5lang/english', 'roe-us-1999'), None),
    'cs': ('complete-cz-2007', 'the Czech Complete (2007)',
           1250, (), (VERSIONS + 'complete-cz-collectors', None)),
    'de': ('sod-de-2000', 'the German Shadow of Death (2000)', 1252, ('sod-3.0-us',),
           (VERSIONS + 'roe-de-1.3-patch', None)),
    'it-roe': ('roe-it-1999', 'the Italian Restoration of Erathia (1999)', 1252, ('roe-us-1999',),
               ('roe-it-1999', VERSIONS + 'roe-1.0-us')),
    'es-roe': ('roe-es-1999', 'the Spanish Restoration of Erathia (1999)', 1252, ('roe-us-1999',),
               ('roe-es-1999', None)),
    'fr-chronicles': ('chronicles-warlords-eu-5lang/french',
                      'the French Heroes Chronicles: Warlords of the Wasteland (2000)', 1252,
                      ('chronicles-warlords-eu-5lang/english', 'roe-us-1999'), None),
    'de-chronicles': ('chronicles-warlords-eu-5lang/german',
                      'the German Heroes Chronicles: Warlords of the Wasteland (2000)', 1252,
                      ('chronicles-warlords-eu-5lang/english', 'roe-us-1999'), None),
    'it-chronicles': ('chronicles-warlords-eu-5lang/italian',
                      'the Italian Heroes Chronicles: Warlords of the Wasteland (2000)', 1252,
                      ('chronicles-warlords-eu-5lang/english', 'roe-us-1999'), None),
    'es-chronicles': ('chronicles-warlords-eu-5lang/spanish',
                      'the Spanish Heroes Chronicles: Warlords of the Wasteland (2000)', 1252,
                      ('chronicles-warlords-eu-5lang/english', 'roe-us-1999'), None),
}.items()}

# name: as the release's installer gives its language (docs/localization.md,
#   language names).
# releases: in the order of preference.
# fonts: more releases whose fonts may stand in, for a language whose own
#   releases have none as close to Complete's.
Pack = collections.namedtuple('Pack', 'name codepage releases fonts')

PACKS = {
    'ru': Pack('Русский', 1251, ('ru',), ()),
    'pl': Pack('Polski', 1250, ('pl',), ()),
    'fr': Pack('Français', 1252, ('fr', 'fr-chronicles'), ('es-roe',)),
    'cs': Pack('Čeština', 1250, ('cs',), ()),
    'de': Pack('Deutsch', 1252, ('de', 'de-chronicles'), ('es-roe',)),
    'es': Pack('Español', 1252, ('es-chronicles', 'es-roe'), ('de',)),
    'it': Pack('Italiano', 1252, ('it-chronicles', 'it-roe'), ('es-roe', 'de')),
    'zh-tw': Pack('中文(繁體)', 950, ('zh-tw',), ()),
    'zh-cn': Pack('中文(简体)', 936, ('zh-cn-chronicles', 'zh-cn'), ()),
}

# The releases whose maps and campaigns are Complete's in the pack's language
# (release_maps.py). The expansions have only their own; the Shadow of Death
# has the maps of the first game too, and Complete those of all three.
MapRelease = collections.namedtuple('MapRelease', 'folder label codepage')

MAP_RELEASES = {key: MapRelease(release.folder, release.label, release.codepage)
                for key, release in RELEASES.items() if 'chronicles' not in key}
MAP_RELEASES.update((name, MapRelease(*fields)) for name, fields in {
    'de-roe': ('roe-de', 'the German Restoration of Erathia (1999)', 1252),
    'zh-cn-ab': ('ab-chs', "the Simplified Chinese Armageddon's Blade", 936),
    'zh-cn-roe': ('roe-chs', 'the Simplified Chinese Restoration of Erathia', 936),
    'en-ab': ('ab-us-1999', "the English Armageddon's Blade 1.0 (1999)", 1252),
    'en-sod': ('sod-3.0-us', 'the English Shadow of Death 3.0', 1252),
    'en-roe': ('roe-us-1999', 'the English Restoration of Erathia (1999)', 1252),
}.items())

MAPS = {
    'ru': ('ru',), 'pl': ('pl',), 'fr': ('fr',), 'cs': ('cs',),
    'de': ('de', 'de-roe'),
    'es': ('es-roe',), 'it': ('it-roe',),
    'zh-tw': ('zh-tw',), 'zh-cn': ('zh-cn', 'zh-cn-ab', 'zh-cn-roe'),
}

# The English editions they were made from, the first game first.
ENGLISH_MAPS = ('en-roe', 'en-ab', 'en-sod')

# Why the maps of an edition stay in English, where more is known than that no
# release of it in the language has turned up.
WITHOUT_MAPS = {
    ('de', 'en-ab'): "the German Armageddon's Blade was sold with the English disc",
    ('es', 'en-ab'): "the Spanish release has the first game only",
    ('es', 'en-sod'): "the Spanish release has the first game only",
    ('it', 'en-ab'): "the Italian release has the first game only",
    ('it', 'en-sod'): "the Italian release has the first game only",
    ('zh-tw', 'en-ab'): "the Traditional Chinese Shadow of Death does not have the maps of"
                        " Armageddon's Blade",
}
