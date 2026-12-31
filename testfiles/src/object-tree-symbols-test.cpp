#include <gtest/gtest.h>

#include "document.h"
#include "inkscape.h"
#include "object/sp-defs.h"
#include "object/sp-object.h"
#include "qt/ui/object-tree-model.h"
#include "util/document-symbols.h"
#include "xml/document.h"
#include "xml/node.h"

using namespace Linea::UI;

class ObjectTreeSymbolsTest : public ::testing::Test {
protected:
    void SetUp() override {
        Linea::Application::create(false);
    }

    std::unique_ptr<SPDocument> makeDocument(bool withSymbols) {
        std::string svg = withSymbols
            ? "<svg xmlns='http://www.w3.org/2000/svg'><defs>"
              "<symbol id='first'><title>First Symbol</title><rect width='10' height='20'/></symbol>"
              "<symbol id='second'/></defs></svg>"
            : "<svg xmlns='http://www.w3.org/2000/svg'><defs/></svg>";
        return SPDocument::createNewDocFromMem(svg);
    }
};

TEST_F(ObjectTreeSymbolsTest, InitialSymbolsAndDocumentSwitch) {
    auto document = makeDocument(true);
    auto empty = makeDocument(false);
    ASSERT_NE(document, nullptr);
    ASSERT_NE(empty, nullptr);
    ObjectTreeModel model;
    model.buildTree(document.get());
    auto index = model.indexForVirtualType(VirtualNodeType::Symbols);
    ASSERT_TRUE(index.isValid());
    EXPECT_EQ(index.parent(), model.indexForVirtualType(VirtualNodeType::Document));
    EXPECT_EQ(index.data().toString(), QStringLiteral("Symbols"));

    auto symbols = document_symbols(document.get());
    ASSERT_EQ(symbols.size(), 2);
    EXPECT_EQ(symbols[0].id, QStringLiteral("first"));
    EXPECT_EQ(symbols[0].title, QStringLiteral("First Symbol"));
    EXPECT_EQ(symbols[1].title, QStringLiteral("second"));
    EXPECT_EQ(symbols[0].document, document.get());

    model.buildTree(empty.get());
    EXPECT_FALSE(model.indexForVirtualType(VirtualNodeType::Symbols).isValid());
    EXPECT_TRUE(document_symbols(empty.get()).empty());
    document->getObjectById("first")->deleteObject();
    document->getObjectById("second")->deleteObject();
    EXPECT_FALSE(model.indexForVirtualType(VirtualNodeType::Symbols).isValid());
    model.buildTree(nullptr);
    EXPECT_EQ(model.rowCount(), 0);
    EXPECT_TRUE(document_symbols(nullptr).empty());
}

TEST_F(ObjectTreeSymbolsTest, LiveSymbolsDoNotResetTheTree) {
    auto document = makeDocument(false);
    ASSERT_NE(document, nullptr);
    ObjectTreeModel model;
    model.buildTree(document.get());
    EXPECT_FALSE(model.indexForVirtualType(VirtualNodeType::Symbols).isValid());
    QPersistentModelIndex styles = model.indexForVirtualType(VirtualNodeType::Styles);
    int resets = 0;
    QObject::connect(&model, &QAbstractItemModel::modelReset, [&] { ++resets; });

    auto repr = document->getReprDoc()->createElement("svg:symbol");
    repr->setAttribute("id", "added");
    document->getDefs()->getRepr()->addChild(repr, nullptr);
    Linea::GC::release(repr);
    EXPECT_TRUE(model.indexForVirtualType(VirtualNodeType::Symbols).isValid());
    auto symbol = document->getObjectById("added");
    ASSERT_NE(symbol, nullptr);
    symbol->deleteObject();
    EXPECT_FALSE(model.indexForVirtualType(VirtualNodeType::Symbols).isValid());
    EXPECT_TRUE(styles.isValid());
    EXPECT_EQ(resets, 0);
}
