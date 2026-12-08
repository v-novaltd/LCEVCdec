# Copyright (c) V-Nova International Limited 2023-2026. All rights reserved.
# This software is licensed under the BSD-3-Clause-Clear License by V-Nova Limited.
# No patent licenses are granted under this license. For enquiries about patent licenses,
# please contact legal@v-nova.com.
# The LCEVCdec software is a stand-alone project and is NOT A CONTRIBUTION to any other project.
# If the software is incorporated into another project, THE TERMS OF THE BSD-3-CLAUSE-CLEAR LICENSE
# AND THE ADDITIONAL LICENSING INFORMATION CONTAINED IN THIS FILE MUST BE MAINTAINED, AND THE
# SOFTWARE DOES NOT AND MUST NOT ADOPT THE LICENSE OF THE INCORPORATING PROJECT. However, the
# software may be incorporated into a project under a compatible license provided the requirements
# of the BSD-3-Clause-Clear license are respected, and V-Nova Limited remains
# licensor of the software ONLY UNDER the BSD-3-Clause-Clear license (not the compatible license).
# ANY ONWARD DISTRIBUTION, WHETHER STAND-ALONE OR AS PART OF ANY OTHER PROJECT, REMAINS SUBJECT TO
# THE EXCLUSION OF PATENT LICENSES PROVISION OF THE BSD-3-CLAUSE-CLEAR LICENSE.

import os
import shutil
from datetime import datetime
from subprocess import check_output
from urllib.parse import unquote, urlsplit

from docutils import nodes
from sphinx import addnodes

project = 'LCEVC Decoder SDK'
copyright = f'V-Nova International Limited {datetime.now().year}. All rights reserved'
author = 'V-Nova Ltd.'
# CMake passes these on the sphinx-build command line.
release = 'Unknown'
version = 'Unknown'
on_readthedocs = os.environ.get('READTHEDOCS') == 'True'
if on_readthedocs:
    describe = ['git', '-C', os.path.dirname(__file__),
                'describe', '--tags', '--match', '*.*.*', '--always']
    release = check_output([*describe, '--dirty'], text=True).strip()
    version = check_output([*describe, '--abbrev=0'], text=True).strip()

# General configuration
extensions = [
    'breathe',
    'myst_parser',
    'sphinx_rtd_theme',
    'sphinxcontrib.plantuml',
    'sphinx.ext.autosectionlabel'
]

java_path = os.environ.get('JAVA_PATH', shutil.which('java'))
assert java_path, 'Cannot find a java executable, ensure java is installed and force the path ' \
                  'with "JAVA_PATH" environment var'
plantuml_path = os.environ.get('PLANTUML_JAR_PATH', '/usr/share/plantuml/plantuml.jar')
assert os.path.isfile(plantuml_path), 'Cannot find a plantuml.jar, please download from https://plantuml.com/download ' \
                                      'and set the path with "PLANTUML_JAR_PATH" environment var'
plantuml = f'{java_path} -jar -Djava.net.useSystemProxies=true -Djava.awt.headless=true {plantuml_path}'
plantuml_output_format = 'svg'

templates_path = ['_templates']
exclude_patterns = []

autosectionlabel_prefix_document = True
html_theme = 'sphinx_rtd_theme'
html_static_path = ['.']
html_logo = 'lcevc-logo.png'

# Breathe Configuration
breathe_default_project = "LCEVCdec"
if on_readthedocs:
    breathe_projects = {'LCEVCdec': '../../build/readthedocs/docs/sphinx/docs/xml'}

suppress_warnings = [
    'ref.identifier',  # Allows opaque typedef structs to be referenced from doxygen
    'myst.header'      # Allows .md headers to be in wrong order.
]


def resolve_readme_paths(app, doctree):
    if app.env.docname != 'introduction':
        return

    for image in doctree.findall(nodes.image):
        if image['uri'].startswith('docs/'):
            image['uri'] = '../../' + image['uri']

    for link in doctree.findall(addnodes.pending_xref):
        if link.get('reftype') != 'myst' or link.get('refdomain') is not None:
            continue

        target = link['reftarget']
        uri = urlsplit(target)
        if uri.scheme or uri.netloc or not uri.path or uri.path.startswith('/'):
            continue

        path = os.path.join(app.srcdir, '../..', unquote(uri.path))
        if os.path.exists(path):
            view = 'tree' if os.path.isdir(path) else 'blob'
            url = f'https://github.com/v-novaltd/LCEVCdec/{view}/main/{target}'
            link.replace_self(nodes.reference('', '', *link.children, refuri=url))


def setup(app):
    app.add_css_file('custom.css')
    # Rebase README image paths before Sphinx collects images.
    app.connect('doctree-read', resolve_readme_paths, priority=400)


nitpick_ignore = [
    ('cpp:identifier', 'int8_t'),
    ('cpp:identifier', 'int16_t'),
    ('cpp:identifier', 'int32_t'),
    ('cpp:identifier', 'int64_t'),
    ('cpp:identifier', 'uint8_t'),
    ('cpp:identifier', 'uint16_t'),
    ('cpp:identifier', 'uint32_t'),
    ('cpp:identifier', 'uint64_t'),
    ('cpp:identifier', 'intptr_t'),
    ('cpp:identifier', 'uintptr_t'),
]
