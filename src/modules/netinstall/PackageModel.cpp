/* === This file is part of Calamares - <https://calamares.io> ===
 *
 *   SPDX-FileCopyrightText: 2017 Kyle Robbertze <kyle@aims.ac.za>
 *   SPDX-FileCopyrightText: 2017-2018 2020, Adriaan de Groot <groot@kde.org>
 *   SPDX-FileCopyrightText: 2023 Vladislav Nepogodin <nepogodin.vlad@gmail.com>
 *   SPDX-License-Identifier: GPL-3.0-or-later
 *
 *   Calamares is Free Software: see the License-Identifier above.
 *
 */

#include "PackageModel.h"

#include "compat/Variant.h"
#include "utils/Logger.h"
#include "utils/Retranslator.h"
#include "utils/System.h"
#include "utils/Variant.h"
#include "utils/Yaml.h"
#include "widgets/TranslationFix.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

#include <QMessageBox>

static bool gShowConfError{};

/// Recursive helper for setSelections()
static void
updateSelections( const QStringList& selectNames, const QStringList& unselectNames, PackageTreeItem* item )
{
    for ( int i = 0; i < item->childCount(); i++ )
    {
        auto* child = item->child( i );
        updateSelections( selectNames, unselectNames, child );
    }
    if ( item->isGroup() )
    {
        if ( selectNames.contains( item->name() ) )
        {
            item->setSelected( Qt::CheckState::Checked );
        }
        else if ( unselectNames.contains( item->name() ) )
        {
            item->setSelected( Qt::CheckState::Unchecked );
        }
    }
}

static void
setSelections( const QStringList& selectNames, PackageTreeItem* item )
{
    updateSelections( selectNames, {}, item );
}

/** @brief Collects all the "source" values from @p groupList
 *
 * Iterates over @p groupList and returns all nonempty "source"
 * values from the maps.
 *
 */
static QStringList
collectSources( const QVariantList& groupList )
{
    QStringList sources;
    for ( const QVariant& group : groupList )
    {
        QVariantMap groupMap = group.toMap();
        if ( !groupMap[ "source" ].toString().isEmpty() )
        {
            sources.append( groupMap[ "source" ].toString() );
        }
    }

    return sources;
}

QStringList
PackageModel::getPackageNames( PackageTreeItem* item ) const
{
    QStringList packageNames;
    if ( item->isPackage() )  // package
    {
        packageNames << item->packageName();
    }
    else
    {
        const auto itemPackages = getItemPackages( item );
        for ( const auto& itemPackage : itemPackages ) {
            packageNames << getPackageNames( itemPackage );
        }
    }

    return packageNames;
}

QStringList
PackageModel::getPackageNames( const PackageTreeItem::List& itemList ) const
{
    QStringList packageNames;
    for ( const auto& itemPackage : itemList ) {
        packageNames << getPackageNames( itemPackage );
    }

    return packageNames;
}

void
PackageModel::setUpdateNextCall( std::function<void(bool)> fn )
{
    m_nextUpdateCall = std::move( fn );
}

PackageModel::PackageModel( QObject* parent )
    : QAbstractItemModel( parent )
{
    Calamares::Retranslator::attach(
        this,
        [ this ]()
        {
            if ( m_rootItem && m_rootItem->childCount() > 0 )
            {
                emit layoutChanged();
            }
            emit headerDataChanged( Qt::Horizontal, NameColumn, DescriptionColumn );
        } );
}

PackageModel::~PackageModel()
{
    delete m_rootItem;
}

QModelIndex
PackageModel::index( int row, int column, const QModelIndex& parent ) const
{
    if ( !m_rootItem || !hasIndex( row, column, parent ) )
    {
        return QModelIndex();
    }

    PackageTreeItem* parentItem;

    if ( !parent.isValid() )
    {
        parentItem = m_rootItem;
    }
    else
    {
        parentItem = static_cast< PackageTreeItem* >( parent.internalPointer() );
    }

    PackageTreeItem* childItem = parentItem->child( row );
    if ( childItem )
    {
        return createIndex( row, column, childItem );
    }
    else
    {
        return QModelIndex();
    }
}

QModelIndex
PackageModel::parent( const QModelIndex& index ) const
{
    if ( !m_rootItem || !index.isValid() )
    {
        return QModelIndex();
    }

    PackageTreeItem* child = static_cast< PackageTreeItem* >( index.internalPointer() );
    PackageTreeItem* parent = child->parentItem();

    if ( parent == m_rootItem )
    {
        return QModelIndex();
    }
    return createIndex( parent->row(), 0, parent );
}

int
PackageModel::rowCount( const QModelIndex& parent ) const
{
    if ( !m_rootItem || ( parent.column() > 0 ) )
    {
        return 0;
    }

    PackageTreeItem* parentItem;
    if ( !parent.isValid() )
    {
        parentItem = m_rootItem;
    }
    else
    {
        parentItem = static_cast< PackageTreeItem* >( parent.internalPointer() );
    }

    return parentItem->childCount();
}

int
PackageModel::columnCount( const QModelIndex& ) const
{
    return 2;
}

QVariant
PackageModel::data( const QModelIndex& index, int role ) const
{
    if ( !m_rootItem || !index.isValid() )
    {
        return QVariant();
    }

    PackageTreeItem* item = static_cast< PackageTreeItem* >( index.internalPointer() );
    switch ( role )
    {
    case Qt::CheckStateRole:
        return index.column() == NameColumn ? ( item->isImmutable() ? QVariant() : item->isSelected() ) : QVariant();
    case Qt::DisplayRole:
        return item->isHidden() ? QVariant() : item->data( index.column() );
    case MetaExpandRole:
        return item->isHidden() ? false : item->expandOnStart();
    default:
        return QVariant();
    }
}

bool
PackageModel::setData( const QModelIndex& index, const QVariant& value, int role )
{
    if ( !m_rootItem )
    {
        return false;
    }

    if ( role == Qt::CheckStateRole && index.isValid() )
    {
        PackageTreeItem* item = static_cast< PackageTreeItem* >( index.internalPointer() );
        const auto checkedStateInfo = static_cast< Qt::CheckState >( value.toInt() );
        item->setSelected( checkedStateInfo );

        auto filteredPkgNames = getPackageNames( getPackages() )
            .filter( "cachyos-" );
        const auto dotfilesCount = [](auto&& packageNames) {
            using namespace std::string_view_literals;
            static constexpr std::array kDotfilePackages{"cachyos-gnome-settings"sv, "cachyos-hypr-noctalia"sv, "cachyos-i3wm-settings"sv, "cachyos-kde-settings"sv,
                                                         "cachyos-mango-noctalia"sv, "cachyos-niri-noctalia"sv, "cachyos-openbox-settings"sv, "cachyos-qtile-settings"sv,
                                                         "cachyos-umbriel-settings"sv, "cachyos-wayfire-settings"sv, "cachyos-xfce-settings"sv};

            size_t dotfilesCount{};
            for ( auto&& packageName : packageNames ) {
                const auto pkgnameBytes = packageName.toUtf8();
                if ( std::find(kDotfilePackages.begin(), kDotfilePackages.end(), std::string_view{ pkgnameBytes } ) != kDotfilePackages.end() ) {
                    ++dotfilesCount;
                }
            }
            return dotfilesCount;
        }( std::move( filteredPkgNames ) );

        if ( dotfilesCount > 1 && checkedStateInfo == Qt::CheckState::Checked ) {
            m_nextUpdateCall( false );

            if ( !gShowConfError ) {
                QMessageBox mb( QMessageBox::Critical,
                                tr( "Multiple Environments selected" ),
                                tr( "Oops! Can't Move Forward\nIt seems you've selected multiple Desktop Environments/Window Managers. To continue, kindly uncheck the DE/WM settings package or the entire group. Thank you!" ),
                                QMessageBox::Ok );
                Calamares::fixButtonLabels( &mb );
                mb.exec();
                gShowConfError = true;
            }
        } else if ( dotfilesCount <= 1 ) {
            m_nextUpdateCall( true );
        }

        emit dataChanged( this->index( 0, 0 ),
                          index.sibling( index.column(), index.row() + 1 ),
                          QVector< int >( Qt::CheckStateRole ) );
    }
    return true;
}

Qt::ItemFlags
PackageModel::flags( const QModelIndex& index ) const
{
    if ( !m_rootItem || !index.isValid() )
    {
        return Qt::ItemFlags();
    }
    if ( index.column() == NameColumn )
    {
        PackageTreeItem* item = static_cast< PackageTreeItem* >( index.internalPointer() );
        if ( item->isImmutable() || item->isNoncheckable() )
        {
            return QAbstractItemModel::flags( index );  //Qt::NoItemFlags;
        }
        return Qt::ItemIsUserCheckable | QAbstractItemModel::flags( index );
    }
    return QAbstractItemModel::flags( index );
}

QVariant
PackageModel::headerData( int section, Qt::Orientation orientation, int role ) const
{
    if ( orientation == Qt::Horizontal && role == Qt::DisplayRole )
    {
        return ( section == NameColumn ) ? tr( "Name" ) : tr( "Description" );
    }
    return QVariant();
}

void
PackageModel::setSelections( const QStringList& selectNames )
{
    if ( m_rootItem )
    {
        ::setSelections( selectNames, m_rootItem );
    }
}

void
PackageModel::updateSelections( const QStringList& selectNames, const QStringList& unselectNames )
{
    if ( m_rootItem )
    {
        ::updateSelections( selectNames, unselectNames, m_rootItem );
    }
}

PackageTreeItem::List
PackageModel::getPackages() const
{
    if ( !m_rootItem )
    {
        return PackageTreeItem::List();
    }

    auto items = getItemPackages( m_rootItem );
    for ( auto package : m_hiddenItems )
    {
        if ( package->hiddenSelected() )
        {
            items.append( getItemPackages( package ) );
        }
    }
    return items;
}

PackageTreeItem::List
PackageModel::getItemPackages( PackageTreeItem* item ) const
{
    PackageTreeItem::List selectedPackages;
    for ( int i = 0; i < item->childCount(); i++ )
    {
        auto* child = item->child( i );
        if ( child->isSelected() == Qt::Unchecked )
        {
            continue;
        }

        if ( child->isPackage() )  // package
        {
            selectedPackages.append( child );
        }
        else
        {
            selectedPackages.append( getItemPackages( child ) );
        }
    }
    return selectedPackages;
}

void
PackageModel::setupModelData( const QVariantList& groupList, PackageTreeItem* parent )
{
    QString targetPlatform = Calamares::System::instance()->getTargetPlatform();
    for ( const auto& group : groupList )
    {
        QVariantMap groupMap = group.toMap();
        if ( groupMap.isEmpty() )
        {
            continue;
        }

        PackageTreeItem* item = new PackageTreeItem( groupMap, PackageTreeItem::GroupTag { parent } );
        if ( groupMap.contains( "selected" ) )
        {
            item->setSelected( Calamares::getBool( groupMap, "selected", false ) ? Qt::Checked : Qt::Unchecked );
        }
        if ( groupMap.contains( "packages" ) )
        {
            for ( const auto& packageName : groupMap.value( "packages" ).toList() )
            {
                if ( Calamares::typeOf( packageName ) == Calamares::StringVariantType )
                {
                    item->appendChild( new PackageTreeItem( packageName.toString(), item ) );
                }
                else
                {
                    QVariantMap m = packageName.toMap();
                    if ( !m.isEmpty() )
                    {
                        item->appendChild( new PackageTreeItem( m, PackageTreeItem::PackageTag { item } ) );
                    }
                }
            }
            if ( !item->childCount() )
            {
                cWarning() << "*packages* under" << item->name() << "is empty.";
            }
        }
        if ( groupMap.contains( "subgroups" ) )
        {
            bool haveWarned = false;
            const auto& subgroupValue = groupMap.value( "subgroups" );
            if ( !subgroupValue.canConvert< QVariantList >() )
            {
                cWarning() << "*subgroups* under" << item->name() << "is not a list.";
                haveWarned = true;
            }

            QVariantList subgroups = groupMap.value( "subgroups" ).toList();
            if ( !subgroups.isEmpty() )
            {
                setupModelData( subgroups, item );
                // The children might be checked while the parent isn't (yet).
                // Children are added to their parent (below) without affecting
                // the checked-state -- do it manually. Items with subgroups
                // but no children have only hidden children -- those get
                // handled specially.
                if ( item->childCount() > 0 )
                {
                    item->updateSelected();
                }
            }
            else
            {
                if ( !haveWarned )
                {
                    cWarning() << "*subgroups* list under" << item->name() << "is empty.";
                }
            }
        }
        if ( item->isHidden() )
        {
            if ( item->platform() == targetPlatform || item->platform() == "any" )
            {
                m_hiddenItems.append( item );
                if ( !item->isSelected() )
                {
                    cWarning() << "Item" << ( item->parentItem() ? item->parentItem()->name() : QString() ) << '.'
                               << item->name() << "is hidden, but not selected.";
                }
            }
        }
        else
        {
            if ( item->platform() == targetPlatform || item->platform() == "any" )
            {
                item->setCheckable( true );
                parent->appendChild( item );
            }
        }
    }
}

void
PackageModel::setupModelData( const QVariantList& l )
{
    beginResetModel();
    delete m_rootItem;
    m_rootItem = new PackageTreeItem();
    setupModelData( l, m_rootItem );
    endResetModel();
}

void
PackageModel::appendModelData( const QVariantList& groupList )
{
    if ( m_rootItem )
    {
        beginResetModel();

        const QStringList sources = collectSources( groupList );

        if ( !sources.isEmpty() )
        {
            // Prune any existing data from the same source
            QList< int > removeList;
            for ( int i = 0; i < m_rootItem->childCount(); i++ )
            {
                PackageTreeItem* child = m_rootItem->child( i );
                if ( sources.contains( child->source() ) )
                {
                    removeList.insert( 0, i );
                }
            }
            for ( const int& item : std::as_const( removeList ) )
            {
                m_rootItem->removeChild( item );
            }
        }

        // Add the new data to the model
        setupModelData( groupList, m_rootItem );

        endResetModel();
    }
}
