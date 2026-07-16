# Third-party notices

Engineer Toolbox itself is distributed under the MIT License. The precompiled
Windows package also contains third-party runtime components.

## Qt 6.8.3

The application dynamically links to Qt 6 libraries and loads Qt plugins at
runtime. Qt is Copyright (C) The Qt Company Ltd. and other contributors.

The Qt libraries bundled with the community build are available under the GNU
Lesser General Public License version 3 (LGPL-3.0-only), the GNU General Public
License version 3 (GPL-3.0-only), or commercial Qt terms, depending on the
individual module. Copies of GPL-3.0 and LGPL-3.0 are included in the release
package under `LICENSES/`.

The application does not prevent replacing the bundled Qt DLLs with compatible
modified builds. Project source and build instructions are available in this
repository.

- Qt licensing: https://www.qt.io/licensing
- Qt source archives: https://download.qt.io/archive/qt/6.8/6.8.3/single/

## Microsoft Visual C++ runtime and Windows runtime components

The Windows package may include Microsoft Visual C++ runtime and graphics
runtime files installed by the Microsoft/Qt deployment tools. Those files are
redistributed under their applicable Microsoft license terms and are not
covered by this project's MIT License.
