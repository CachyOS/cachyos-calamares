/* === This file is part of Calamares - <https://calamares.io> ===
 *
 *   SPDX-FileCopyrightText: 2020 Adriaan de Groot <groot@kde.org>
 *   SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   Calamares is Free Software: see the License-Identifier above.
 *
 */
#include "AdditionalLayoutInfo.h"
#include "Config.h"
#include "GlobalStorage.h"
#include "JobQueue.h"
#include "SetKeyboardLayoutJob.h"
#include "utils/Logger.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

// Internals of SetKeyboardLayoutJob.cpp
extern QString findLegacyKeymap( const QString& layout, const QString& model, const QString& variant );
extern QStringList variantList( const AdditionalLayoutInfo& additionalLayoutInfo, const QString& variant );
extern QStringList
vconsoleXkbLines( const QString& model, const QStringList& layouts, const QStringList& variants, const QString& options );

class KeyboardLayoutTests : public QObject
{
    Q_OBJECT
public:
    KeyboardLayoutTests() {}
    ~KeyboardLayoutTests() override {}

private Q_SLOTS:
    void initTestCase();

    void testSimpleLayoutLookup_data();
    void testSimpleLayoutLookup();
    void testVariantList_data();
    void testVariantList();
    void testVConsoleXkbLines_data();
    void testVConsoleXkbLines();
    void testAdditionalLayoutInfo_data();
    void testAdditionalLayoutInfo();
    void testAdditionalLayoutXkb_data();
    void testAdditionalLayoutXkb();
    void testSetKeyboardLayoutJob();
};

void
KeyboardLayoutTests::initTestCase()
{
    Logger::setupLogLevel( Logger::LOGDEBUG );
}

void
KeyboardLayoutTests::testSimpleLayoutLookup_data()
{
    QTest::addColumn< QString >( "layout" );
    QTest::addColumn< QString >( "model" );
    QTest::addColumn< QString >( "variant" );
    QTest::addColumn< QString >( "vconsole" );

    QTest::newRow( "us" ) << QString( "us" ) << QString() << QString() << QString( "us" );
    QTest::newRow( "turkish default" ) << QString( "tr" ) << QString() << QString() << QString( "trq" );
    QTest::newRow( "turkish alt-q" ) << QString( "tr" ) << QString() << QString( "alt" ) << QString( "trq" );
    QTest::newRow( "turkish f" ) << QString( "tr" ) << QString() << QString( "f" ) << QString( "trf" );
    QTest::newRow( "italian" ) << QString( "it" ) << QString( "pc105" ) << QString() << QString( "it" );
}


void
KeyboardLayoutTests::testSimpleLayoutLookup()
{
    QFETCH( QString, layout );
    QFETCH( QString, model );
    QFETCH( QString, variant );
    QFETCH( QString, vconsole );

    QCOMPARE( findLegacyKeymap( layout, model, variant ), vconsole );
}

void
KeyboardLayoutTests::testVariantList_data()
{
    QTest::addColumn< QString >( "additionalLayout" );
    QTest::addColumn< QString >( "additionalVariant" );
    QTest::addColumn< QString >( "variant" );
    QTest::addColumn< QStringList >( "expected" );

    QTest::newRow( "selected variant only" ) << QString() << QString() << QStringLiteral( "dvorak" )
                                             << QStringList { QStringLiteral( "dvorak" ) };
    QTest::newRow( "no layouts or variants" ) << QString() << QString() << QString() << QStringList {};
    QTest::newRow( "ignore additional variant without layout" ) << QString() << QStringLiteral( "intl" )
                                                                << QStringLiteral( "dvorak" )
                                                                << QStringList { QStringLiteral( "dvorak" ) };
    QTest::newRow( "additional layout with selected variant" ) << QStringLiteral( "us" ) << QString()
                                                              << QStringLiteral( "phonetic" )
                                                              << QStringList { QString(), QStringLiteral( "phonetic" ) };
    QTest::newRow( "additional layout with additional variant" ) << QStringLiteral( "us" ) << QStringLiteral( "intl" )
                                                                << QString()
                                                                << QStringList { QStringLiteral( "intl" ), QString() };
    QTest::newRow( "additional layout with no variants" ) << QStringLiteral( "us" ) << QString() << QString()
                                                          << QStringList {};
}

void
KeyboardLayoutTests::testVariantList()
{
    QFETCH( QString, additionalLayout );
    QFETCH( QString, additionalVariant );
    QFETCH( QString, variant );
    QFETCH( QStringList, expected );

    AdditionalLayoutInfo additionalLayoutInfo;
    additionalLayoutInfo.additionalLayout = additionalLayout;
    additionalLayoutInfo.additionalVariant = additionalVariant;

    QCOMPARE( variantList( additionalLayoutInfo, variant ), expected );
}

void
KeyboardLayoutTests::testVConsoleXkbLines_data()
{
    QTest::addColumn< QString >( "model" );
    QTest::addColumn< QStringList >( "layouts" );
    QTest::addColumn< QStringList >( "variants" );
    QTest::addColumn< QString >( "options" );
    QTest::addColumn< QStringList >( "expected" );

    QTest::newRow( "simple layout" ) << QStringLiteral( "pc105" ) << QStringList { QStringLiteral( "de" ) }
                                     << QStringList {} << QString()
                                     << QStringList { QStringLiteral( "XKBLAYOUT=de" ),
                                                      QStringLiteral( "XKBMODEL=pc105" ) };
    QTest::newRow( "additional layout" )
        << QStringLiteral( "pc105" ) << QStringList { QStringLiteral( "us" ), QStringLiteral( "ua" ) }
        << QStringList { QString(), QStringLiteral( "phonetic" ) } << QStringLiteral( "grp:alt_shift_toggle" )
        << QStringList { QStringLiteral( "XKBLAYOUT=us,ua" ),
                         QStringLiteral( "XKBMODEL=pc105" ),
                         QStringLiteral( "XKBVARIANT=,phonetic" ),
                         QStringLiteral( "XKBOPTIONS=grp:alt_shift_toggle" ) };
}

void
KeyboardLayoutTests::testVConsoleXkbLines()
{
    QFETCH( QString, model );
    QFETCH( QStringList, layouts );
    QFETCH( QStringList, variants );
    QFETCH( QString, options );
    QFETCH( QStringList, expected );

    QCOMPARE( vconsoleXkbLines( model, layouts, variants, options ), expected );
}


void
KeyboardLayoutTests::testAdditionalLayoutInfo_data()
{
    QTest::addColumn< QString >( "layout" );
    QTest::addColumn< QString >( "variant" );
    QTest::addColumn< QString >( "additionalLayout" );
    QTest::addColumn< QString >( "additionalVariant" );
    QTest::addColumn< QString >( "vconsoleKeymap" );

    QTest::newRow( "us default" ) << QStringLiteral( "us" ) << QString() << QString() << QString() << QString();
    QTest::newRow( "us intl" ) << QStringLiteral( "us" ) << QStringLiteral( "intl" ) << QString() << QString()
                               << QString();
    QTest::newRow( "us russian phonetic" )
        << QStringLiteral( "us" ) << QStringLiteral( "rus" ) << QStringLiteral( "us" ) << QString()
        << QStringLiteral( "ruwin_alt_sh-UTF-8" );
    QTest::newRow( "us cherokee" ) << QStringLiteral( "us" ) << QStringLiteral( "chr" ) << QStringLiteral( "us" )
                                   << QString() << QStringLiteral( "us" );
    QTest::newRow( "de russian phonetic" ) << QStringLiteral( "de" ) << QStringLiteral( "ru" ) << QStringLiteral( "de" )
                                           << QString() << QStringLiteral( "ruwin_alt_sh-UTF-8" );
    QTest::newRow( "cz russian phonetic" )
        << QStringLiteral( "cz" ) << QStringLiteral( "rus" ) << QStringLiteral( "cz" ) << QString()
        << QStringLiteral( "ruwin_alt_sh-UTF-8" );
    QTest::newRow( "br russian phonetic" )
        << QStringLiteral( "br" ) << QStringLiteral( "rus" ) << QStringLiteral( "br" ) << QString()
        << QStringLiteral( "ruwin_alt_sh-UTF-8" );
    QTest::newRow( "pl russian phonetic dvorak" )
        << QStringLiteral( "pl" ) << QStringLiteral( "ru_phonetic_dvorak" ) << QStringLiteral( "pl" ) << QString()
        << QStringLiteral( "ruwin_alt_sh-UTF-8" );
    QTest::newRow( "fr georgian" ) << QStringLiteral( "fr" ) << QStringLiteral( "geo" ) << QStringLiteral( "fr" )
                                   << QString() << QStringLiteral( "fr" );
    QTest::newRow( "ru default" ) << QStringLiteral( "ru" ) << QString() << QStringLiteral( "us" ) << QString()
                                  << QStringLiteral( "ruwin_alt_sh-UTF-8" );
    QTest::newRow( "ru phonetic" ) << QStringLiteral( "ru" ) << QStringLiteral( "phonetic" ) << QStringLiteral( "us" )
                                   << QString() << QStringLiteral( "ruwin_alt_sh-UTF-8" );
}

void
KeyboardLayoutTests::testAdditionalLayoutInfo()
{
    QFETCH( QString, layout );
    QFETCH( QString, variant );
    QFETCH( QString, additionalLayout );
    QFETCH( QString, additionalVariant );
    QFETCH( QString, vconsoleKeymap );

    const auto info = Config::getAdditionalLayoutInfo( layout, variant );
    QCOMPARE( info.additionalLayout, additionalLayout );
    QCOMPARE( info.additionalVariant, additionalVariant );
    QCOMPARE( info.vconsoleKeymap, vconsoleKeymap );
}

void
KeyboardLayoutTests::testAdditionalLayoutXkb_data()
{
    QTest::addColumn< QString >( "layout" );
    QTest::addColumn< QString >( "variant" );
    QTest::addColumn< QStringList >( "expected" );

    QTest::newRow( "us russian phonetic" ) << QStringLiteral( "us" ) << QStringLiteral( "rus" )
                                           << QStringList { QStringLiteral( "XKBLAYOUT=us,us" ),
                                                            QStringLiteral( "XKBMODEL=pc105" ),
                                                            QStringLiteral( "XKBVARIANT=,rus" ),
                                                            QStringLiteral( "XKBOPTIONS=grp:ctrl_shift_toggle" ) };
    QTest::newRow( "de russian phonetic" ) << QStringLiteral( "de" ) << QStringLiteral( "ru" )
                                           << QStringList { QStringLiteral( "XKBLAYOUT=de,de" ),
                                                            QStringLiteral( "XKBMODEL=pc105" ),
                                                            QStringLiteral( "XKBVARIANT=,ru" ),
                                                            QStringLiteral( "XKBOPTIONS=grp:ctrl_shift_toggle" ) };
    QTest::newRow( "ru default" ) << QStringLiteral( "ru" ) << QString()
                                  << QStringList { QStringLiteral( "XKBLAYOUT=us,ru" ),
                                                   QStringLiteral( "XKBMODEL=pc105" ),
                                                   QStringLiteral( "XKBOPTIONS=grp:ctrl_shift_toggle" ) };
    QTest::newRow( "ru phonetic" ) << QStringLiteral( "ru" ) << QStringLiteral( "phonetic" )
                                   << QStringList { QStringLiteral( "XKBLAYOUT=us,ru" ),
                                                    QStringLiteral( "XKBMODEL=pc105" ),
                                                    QStringLiteral( "XKBVARIANT=,phonetic" ),
                                                    QStringLiteral( "XKBOPTIONS=grp:ctrl_shift_toggle" ) };
}

void
KeyboardLayoutTests::testAdditionalLayoutXkb()
{
    QFETCH( QString, layout );
    QFETCH( QString, variant );
    QFETCH( QStringList, expected );

    auto info = Config::getAdditionalLayoutInfo( layout, variant );
    info.groupSwitcher = QStringLiteral( "grp:ctrl_shift_toggle" );
    const QStringList layouts { info.additionalLayout, layout };
    const QStringList variants = variantList( info, variant );

    QCOMPARE( vconsoleXkbLines( QStringLiteral( "pc105" ), layouts, variants, info.groupSwitcher ), expected );
}

void
KeyboardLayoutTests::testSetKeyboardLayoutJob()
{
    if ( !Calamares::JobQueue::instance() )
    {
        (void)new Calamares::JobQueue();
    }
    auto* gs = Calamares::JobQueue::instance()->globalStorage();
    QTemporaryDir root;
    QVERIFY( root.isValid() );
    QVERIFY( QDir( root.path() ).mkpath( "etc" ) );
    gs->insert( "rootMountPoint", root.path() );

    auto info = Config::getAdditionalLayoutInfo( "us", "rus" );
    info.groupSwitcher = QStringLiteral( "grp:ctrl_shift_toggle" );

    SetKeyboardLayoutJob job( QStringLiteral( "pc105" ),
                              QStringLiteral( "us" ),
                              QStringLiteral( "rus" ),
                              info,
                              QStringLiteral( "00-keyboard.conf" ),
                              QString(),
                              false,
                              false );
    const auto result = job.exec();
    QVERIFY2( result.succeeded(), qPrintable( result.message() ) );

    QFile vconsole( QDir( root.path() ).filePath( "etc/vconsole.conf" ) );
    QVERIFY( vconsole.open( QIODevice::ReadOnly | QIODevice::Text ) );
    const QString vconsoleData = QString::fromUtf8( vconsole.readAll() );
    QVERIFY( vconsoleData.contains( QStringLiteral( "KEYMAP=" ) ) );
    QVERIFY( vconsoleData.contains( QStringLiteral( "XKBLAYOUT=us,us\n" ) ) );
    QVERIFY( vconsoleData.contains( QStringLiteral( "XKBVARIANT=,rus\n" ) ) );
    QVERIFY( vconsoleData.contains( QStringLiteral( "XKBOPTIONS=grp:ctrl_shift_toggle\n" ) ) );

    QFile x11( QDir( root.path() ).filePath( "etc/X11/xorg.conf.d/00-keyboard.conf" ) );
    QVERIFY( x11.open( QIODevice::ReadOnly | QIODevice::Text ) );
    const QString x11Data = QString::fromUtf8( x11.readAll() );
    QVERIFY( x11Data.contains( QStringLiteral( "Option \"XkbLayout\" \"us,us\"\n" ) ) );
    QVERIFY( x11Data.contains( QStringLiteral( "Option \"XkbVariant\" \",rus\"\n" ) ) );
    QVERIFY( x11Data.contains( QStringLiteral( "Option \"XkbOptions\" \"grp:ctrl_shift_toggle\"\n" ) ) );
}

QTEST_GUILESS_MAIN( KeyboardLayoutTests )

#include "utils/moc-warnings.h"

#include "Tests.moc"
