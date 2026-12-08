/* === This file is part of Calamares - <https://calamares.io> ===
 *
 *   SPDX-FileCopyrightText: 2016 Teo Mrnjavac <teo@kde.org>
 *   SPDX-FileCopyrightText: 2020 Adriaan de Groot <groot@kde.org>
 *   SPDX-FileCopyrightText: 2023 Evan James <dalto@fastmail.com>
 *   SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   Calamares is Free Software: see the License-Identifier above.
 *
 */


#ifndef ENCRYPTWIDGET_H
#define ENCRYPTWIDGET_H

#include "compat/CheckBox.h"

#include <QWidget>

#include <kpmcore/fs/filesystem.h>

namespace Ui
{
class EncryptWidget;
}  // namespace Ui

class EncryptWidget : public QWidget
{
    Q_OBJECT

public:
    enum class Encryption : unsigned short
    {
        Disabled = 0,
        Unconfirmed,
        Confirmed
    };

    explicit EncryptWidget( QWidget* parent = nullptr );
    ~EncryptWidget() override;

    void setEncryptionCheckbox( bool preCheckEncrypt = false );
    void reset( bool checkVisible = true );

    bool isEncryptionCheckboxChecked();
    Encryption state() const;
    void setText( const QString& text );

    /**
     * @brief setFilesystem sets the filesystem type used for password validation
     * @param fs The FileSystem::Type of the target filesystem
     */
    void setFilesystem( const FileSystem::Type fs );

    QString passphrase() const;

    void retranslate();

signals:
    void stateChanged( Encryption );

private:
    bool isPassphraseValid( const QString& passphrase, const QString& confirm ) const;
    void updateState( const bool notify = true );
    void onPassphraseEdited();
    void onCheckBoxStateChanged( Calamares::checkBoxStateType checked );

    Ui::EncryptWidget* m_ui;
    Encryption m_state = Encryption::Disabled;

    FileSystem::Type m_filesystem = FileSystem::Unknown;
};

#endif  // ENCRYPTWIDGET_H
