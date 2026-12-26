#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <random>
#include <vector>

#include "../Project1/BisectionSolver.h"
#include "../Project1/CubeEquation.h"
#include "../Project1/LinearEquation.h"
#include "../Project1/MyForm.h"
#include "../Project1/SearchSettingsForm.h"
#include "../Project1/QuadraticEquation.h"
#include "../Project1/QuarticEquation.h"

using namespace std;
using namespace PolynomialSolver;
using namespace System;
using namespace System::Drawing;
using namespace System::Windows::Forms;

int HeaderCompileCheck();

namespace
{
    int passed = 0;
    int failed = 0;

    void Check(bool condition, const char* message)
    {
        if (!condition)
        {
            throw gcnew System::Exception(gcnew String(message));
        }
    }

    void Test(const char* name, const function<void()>& action)
    {
        try
        {
            action();
            ++passed;
            cout << "PASS " << name << "\n";
        }
        catch (System::Exception^ error)
        {
            ++failed;
            Console::WriteLine("FAIL {0}: {1}", gcnew String(name), error->Message);
        }
    }

    void Reject(const function<void()>& action)
    {
        bool rejected = false;
        try
        {
            action();
        }
        catch (System::Exception^)
        {
            rejected = true;
        }
        Check(rejected, "invalid input accepted");
    }

    void Roots(const EquationSolver& solver,
               const vector<double>& coefficients,
               const vector<Complex>& expected,
               double tolerance = 1e-6)
    {
        Polynomial polynomial(coefficients);
        Solution solution = solver.Solve(polynomial);
        VerifySolution(polynomial, solution);
        Check(solution.verified, "substitution verification failed");
        Check(solution.roots.size() == expected.size(), "wrong root count");
        auto actual = solution.roots;
        for (Complex root : expected)
        {
            auto nearest = min_element(actual.begin(),
                                       actual.end(),
                                       [root](Complex a, Complex b)
                                       {
                                           return abs(a - root) < abs(b - root);
                                       });
            Check(nearest != actual.end() && abs(*nearest - root) <= tolerance * (1 + abs(root)),
                  "wrong root value");
            Check(polynomial.RelativeResidual(*nearest) <= 1e-6, "substitution failed");
            actual.erase(nearest);
        }
    }

    SearchSettings Settings(double left, double right, double accuracy = 1e-9)
    {
        SearchSettings settings;
        settings.left = left;
        settings.right = right;
        settings.findAll = true;
        settings.accuracy = accuracy;
        return settings;
    }

    Control^ Find(Control^ parent, String^ name)
    {
        if (parent->Name == name)
        {
            return parent;
        }
        for each (Control^ child in parent->Controls)
        {
            Control^ found = Find(child, name);
            if (found != nullptr)
            {
                return found;
            }
        }
        return nullptr;
    }

    TextBox^ Field(Form^ form, String^ name)
    {
        return safe_cast<TextBox^>(Find(form, name));
    }

    ComboBox^ Choice(Form^ form, String^ name)
    {
        return safe_cast<ComboBox^>(Find(form, name));
    }

    void SetCoefficients(Form^ form, String^ prefix, cli::array<String^>^ values)
    {
        for (int i = 0; i < values->Length; ++i)
        {
            Field(form, L"textBox" + prefix + gcnew String(static_cast<wchar_t>(L'A' + i), 1))->Text =
                values[i];
        }
    }

    void Click(Form^ form, String^ name)
    {
        safe_cast<Button^>(Find(form, name))->PerformClick();
        Application::DoEvents();
    }

    ref class SettingsDialogAction
    {
    public:
        Timer^ timer;
        String^ left;
        String^ right;
        String^ accuracy;
        String^ initialLeft;
        String^ initialAccuracy;
        bool cancel;
        bool findAll = true;

        SettingsDialogAction(String^ leftValue, String^ rightValue, String^ accuracyValue, bool cancelValue)
        {
            left = leftValue;
            right = rightValue;
            accuracy = accuracyValue;
            cancel = cancelValue;
            timer = gcnew Timer();
            timer->Interval = 50;
            timer->Tick += gcnew EventHandler(this, &SettingsDialogAction::OnTick);
        }

        void OnTick(Object^, EventArgs^)
        {
            Form^ dialog = Application::OpenForms[L"SearchSettingsForm"];
            if (dialog == nullptr)
            {
                return;
            }
            timer->Stop();
            initialLeft = Field(dialog, L"textBoxLeft")->Text;
            initialAccuracy = Field(dialog, L"textBoxAccuracy")->Text;
            Field(dialog, L"textBoxLeft")->Text = left;
            Field(dialog, L"textBoxRight")->Text = right;
            Bitmap^ preview = gcnew Bitmap(dialog->Width, dialog->Height);
            String^ directory = IO::Path::Combine(AppDomain::CurrentDomain->BaseDirectory, L"previews");
            IO::Directory::CreateDirectory(directory);
            dialog->DrawToBitmap(preview, Rectangle(0, 0, preview->Width, preview->Height));
            preview->Save(IO::Path::Combine(directory, L"settings.png"));
            delete preview;
            Field(dialog, L"textBoxAccuracy")->Text = accuracy;
            safe_cast<CheckBox^>(Find(dialog, L"checkBoxFindAll"))->Checked = findAll;
            if (cancel)
            {
                Click(dialog, L"buttonCancel");
            }
            else
            {
                Click(dialog, L"buttonApply");
            }
        }
    };

    SettingsDialogAction^ EditSettings(Form^ form, String^ left, String^ right, String^ accuracy, bool cancel, bool findAll = true)
    {
        SettingsDialogAction^ action = gcnew SettingsDialogAction(left, right, accuracy, cancel);
        action->findAll = findAll;
        try
        {
            action->timer->Start();
            Click(form, L"buttonSearchSettings");
        }
        finally
        {
            delete action->timer;
        }
        return action;
    }

    Object^ GraphValue(Control^ graph, String^ name)
    {
        auto flags = Reflection::BindingFlags::Instance | Reflection::BindingFlags::NonPublic;
        return graph->GetType()->GetField(name, flags)->GetValue(graph);
    }

    void GraphEvent(Control^ graph, String^ name, EventArgs^ args)
    {
        auto flags = Reflection::BindingFlags::Instance | Reflection::BindingFlags::NonPublic;
        graph->GetType()->GetMethod(name, flags)->Invoke(graph, gcnew cli::array<Object^>{args});
    }

    void PaintGraph(Control^ graph)
    {
        Bitmap^ bitmap = gcnew Bitmap(Math::Max(1, graph->Width), Math::Max(1, graph->Height));
        try
        {
            graph->DrawToBitmap(bitmap, Rectangle(0, 0, bitmap->Width, bitmap->Height));
        }
        finally
        {
            delete bitmap;
        }
    }

    void LiveInputMatrix()
    {
        Project1::MyForm^ form = gcnew Project1::MyForm();
        try
        {
            form->Show();
            Application::DoEvents();
            auto degree = Choice(form, L"comboBoxDegree");
            auto graph = Find(form, L"graphPanel");
            cli::array<String^>^ names = gcnew cli::array<String^>{L"Linear", L"Quadratic", L"Cube", L"Quartic", L"Fifth"};
            for (int d = 0; d < 5; ++d)
            {
                degree->SelectedIndex = d;
                cli::array<String^>^ values = gcnew cli::array<String^>(d + 2);
                for (int i = 0; i < values->Length; ++i)
                {
                    values[i] = (i + 1).ToString();
                }
                SetCoefficients(form, names[d], values);
                for (int i = 0; i < values->Length; ++i)
                {
                    String^ name = L"textBox" + names[d] + gcnew String(static_cast<wchar_t>(L'A' + i), 1);
                    Field(form, name)->Text = L" -2,75e+1 ";
                    auto data = safe_cast<cli::array<double>^>(GraphValue(graph, L"coefficients_"));
                    Check(data != nullptr && data->Length == d + 2 && data[i] == -27.5,
                          "coefficient field missing live handler");
                }
                PaintGraph(graph);
                String^ first = L"textBox" + names[d] + L"A";
                for each (String^ invalid in gcnew cli::array<String^>{L"", L" ", L"-", L"abc", L"1,2.3", L"NaN", L"Infinity", L"1e309"})
                {
                    Field(form, first)->Text = invalid;
                    Check(GraphValue(graph, L"coefficients_") == nullptr, "invalid text left graph visible");
                    Check(GraphValue(Find(form, L"graphPanel"), L"coefficients_") == nullptr, "invalid text enabled scale reset");
                    PaintGraph(graph);
                    Field(form, first)->Text = L"1";
                    Check(GraphValue(graph, L"coefficients_") != nullptr, "graph did not recover after invalid text");
                }
                Field(form, first)->Text = L"0";
                PaintGraph(graph);
                Field(form, first)->Text = L"1e308";
                PaintGraph(graph);
                Field(form, first)->Text = L"1e-308";
                PaintGraph(graph);
                for each (Drawing::Size size in gcnew cli::array<Drawing::Size>{Drawing::Size(800, 600), Drawing::Size(1400, 900), Drawing::Size(995, 600)})
                {
                    form->Size = size;
                    Application::DoEvents();
                    Check(graph->Width > 300 && graph->Height > 200, "graph collapsed on resize");
                    Check(graph->Right <= graph->Parent->ClientSize.Width && graph->Bottom <= graph->Parent->ClientSize.Height,
                          "graph clipped by parent");
                    PaintGraph(graph);
                }
            }
            Check(Application::OpenForms->Count == 1, "live input opened extra windows");
        }
        finally
        {
            form->Close();
            delete form;
        }
    }

    void GraphInteraction()
    {
        auto graph = gcnew PolynomialSolver::UI::GraphPanel();
        try
        {
            graph->Size = Drawing::Size(600, 400);
            graph->CreateControl();
            graph->SetPolynomial(gcnew cli::array<double>{1, 0, -1}, gcnew cli::array<double>{-1, 1});
            double originalScale = safe_cast<double>(GraphValue(graph, L"scaleX_"));
            double origin = safe_cast<double>(GraphValue(graph, L"originX_"));
            double beforeX = (150 - origin) / originalScale;
            GraphEvent(graph, L"OnMouseWheel", gcnew MouseEventArgs(MouseButtons::None, 0, 150, 100, 120));
            double newScale = safe_cast<double>(GraphValue(graph, L"scaleX_"));
            double newOrigin = safe_cast<double>(GraphValue(graph, L"originX_"));
            Check(newScale > originalScale, "wheel did not zoom");
            Check(Math::Abs((150 - newOrigin) / newScale - beforeX) < 1e-12, "zoom moved point under cursor");
            GraphEvent(graph, L"OnMouseWheel", gcnew MouseEventArgs(MouseButtons::None, 0, 150, 100, -120));
            Check(Math::Abs(safe_cast<double>(GraphValue(graph, L"scaleX_")) - originalScale) < 1e-10, "reverse zoom did not restore scale");
            GraphEvent(graph, L"OnMouseDown", gcnew MouseEventArgs(MouseButtons::Left, 1, 200, 200, 0));
            GraphEvent(graph, L"OnMouseMove", gcnew MouseEventArgs(MouseButtons::Left, 0, 250, 220, 0));
            Check(Math::Abs(safe_cast<double>(GraphValue(graph, L"originX_")) - origin - 50) < 1e-10, "drag did not pan");
            GraphEvent(graph, L"OnMouseUp", gcnew MouseEventArgs(MouseButtons::Left, 1, 250, 220, 0));
            Check(!graph->Capture && !safe_cast<bool>(GraphValue(graph, L"dragging_")), "drag stuck after release");
            graph->ResetView();
            for (int i = 0; i < 150; ++i)
            {
                GraphEvent(graph, L"OnMouseWheel", gcnew MouseEventArgs(MouseButtons::None, 0, 300, 200, i < 75 ? 120 : -120));
                if (i % 10 == 0)
                {
                    PaintGraph(graph);
                }
            }
            graph->ClearGraph();
            GraphEvent(graph, L"OnMouseWheel", gcnew MouseEventArgs(MouseButtons::None, 0, 300, 200, 120));
            PaintGraph(graph);
            graph->Size = Drawing::Size(20, 20);
            graph->SetPolynomial(gcnew cli::array<double>{1, -1}, gcnew cli::array<double>{1});
            Check(safe_cast<bool>(GraphValue(graph, L"fitPending_")), "small graph did not defer fitting");
            graph->Size = Drawing::Size(600, 400);
            Check(!safe_cast<bool>(GraphValue(graph, L"fitPending_")), "resize did not complete fitting");
            PaintGraph(graph);
        }
        finally
        {
            delete graph;
        }
    }

    void ExtremeGraph()
    {
        auto graph = gcnew PolynomialSolver::UI::GraphPanel();
        try
        {
            graph->Size = Drawing::Size(600, 400);
            graph->CreateControl();
            for each (double root in gcnew cli::array<double>{1e308, -1e308, 1e-308, 0})
            {
                graph->SetPolynomial(gcnew cli::array<double>{1, -root}, gcnew cli::array<double>{root});
                graph->ResetView();
                for each (String^ name in gcnew cli::array<String^>{L"scaleX_", L"scaleY_", L"originX_", L"originY_"})
                {
                    double value = safe_cast<double>(GraphValue(graph, name));
                    Check(!Double::IsNaN(value) && !Double::IsInfinity(value), "finite root produced invalid graph coordinates");
                }
                PaintGraph(graph);
            }
        }
        finally
        {
            delete graph;
        }
    }

    void UIValidationAndStress()
    {
        auto form = gcnew Project1::MyForm();
        auto previousCulture = Threading::Thread::CurrentThread->CurrentCulture;
        try
        {
            form->Show();
            Application::DoEvents();
            auto degree = Choice(form, L"comboBoxDegree");
            auto graph = Find(form, L"graphPanel");
            auto history = safe_cast<RichTextBox^>(Find(form, L"richTextBoxHistory"));
            for each (String^ culture in gcnew cli::array<String^>{L"ru-RU", L"en-US"})
            {
                Threading::Thread::CurrentThread->CurrentCulture = gcnew Globalization::CultureInfo(culture);
                SetCoefficients(form, L"Linear", gcnew cli::array<String^>{L"1,5", L"-3.0"});
                int length = history->TextLength;
                Click(form, L"buttonSolve");
                Check(history->Text->Substring(length)->Contains(L"x1 = 2"), "locale changed coefficient parsing");
                Click(form, L"buttonReset");
            }
            SetCoefficients(form, L"Linear", gcnew cli::array<String^>{L"0", L"0"});
            Click(form, L"buttonSolve");
            Check(history->Text->Contains(L"Бесконечно много решений"), "zero polynomial not reported");
            Field(form, L"textBoxLinearB")->Text = L"1";
            Click(form, L"buttonSolve");
            Check(history->Text->Contains(L"Решений нет"), "constant nonzero polynomial not reported");
            Click(form, L"buttonReset");
            degree->SelectedIndex = 1;
            SetCoefficients(form, L"Quadratic", gcnew cli::array<String^>{L"1", L"0", L"1"});
            Click(form, L"buttonSolve");
            Check(history->Text->Contains(L"·(0 − 1i)²") && history->Text->Contains(L"·(0 + 1i)²"),
                  "complex roots not shown in substitution");
            Check(safe_cast<cli::array<double>^>(GraphValue(graph, L"realRoots_"))->Length == 0,
                  "complex roots marked on real graph");
            Field(form, L"textBoxQuadraticA")->Text = L"0";
            int length = history->TextLength;
            Click(form, L"buttonSolve");
            Check(history->Text->Substring(length)->Contains(L"Ошибка"), "zero leading coefficient accepted for solving");
            Check(Find(form, L"buttonSolve")->Visible, "invalid solve locked input");
            Field(form, L"textBoxQuadraticA")->Text = L"";
            length = history->TextLength;
            Click(form, L"buttonSolve");
            Check(history->Text->Substring(length)->Contains(L"Ошибка"), "empty coefficient accepted");
            for (int i = 0; i < 1000; ++i)
            {
                Field(form, L"textBoxQuadraticA")->Text = (i % 20 + 1).ToString();
                Field(form, L"textBoxQuadraticC")->Text = (-i - 1).ToString();
                if (i % 50 == 0)
                {
                    Click(form, L"buttonSolve");
                    Check(safe_cast<cli::array<double>^>(GraphValue(graph, L"realRoots_"))->Length == 2,
                          "repeated solve lost roots");
                    PaintGraph(graph);
                }
            }
            Check(Application::OpenForms->Count == 1, "stress run opened extra windows");
            Check(history->TextLength > length, "stress run lost history");
        }
        finally
        {
            Threading::Thread::CurrentThread->CurrentCulture = previousCulture;
            form->Close();
            delete form;
        }
    }

    void FriendlyControls()
    {
        auto form = gcnew Project1::MyForm();
        try
        {
            form->Show();
            Application::DoEvents();
            auto method = Choice(form, L"comboBoxMethod");
            auto degree = Choice(form, L"comboBoxDegree");
            Check(method->Items[0]->ToString() == L"Аналитический" && method->Items[1]->ToString() == L"Численный",
                  "method names changed");
            Check(method->Visible && !method->Enabled && method->SelectedIndex == 0, "linear method not explained and fixed");
            degree->SelectedIndex = 1;
            Check(method->Visible && !method->Enabled && method->SelectedIndex == 0, "quadratic method not fixed");
            degree->SelectedIndex = 4;
            Check(method->Visible && !method->Enabled && method->SelectedIndex == 1, "quintic numerical method not selected");
            Check(Find(form, L"buttonSearchSettings")->Visible, "root search dialog button missing");
            Check(Find(form, L"textBoxSearchLeft") == nullptr, "root search fields still embedded");
            auto settings = EditSettings(form, L"0", L"4", L"1e-9", false);
            Check(settings->initialLeft == L"", "dialog bounds not initially blank");
            degree->SelectedIndex = 2;
            Check(method->Enabled, "cubic method cannot be changed");
            method->SelectedIndex = 0;
            Check(Find(form, L"buttonSearchSettings")->Visible, "search dialog inaccessible for comparison");
            SetCoefficients(form, L"Cube", gcnew cli::array<String^>{L"1", L"0", L"0", L"-1"});
            Click(form, L"buttonCompare");
            Check(Application::OpenForms[L"SearchSettingsForm"] == nullptr, "search dialog did not close");
            degree->SelectedIndex = 1;
            SetCoefficients(form, L"Quadratic", gcnew cli::array<String^>{L"1", L"0", L"-1"});
            auto graph = Find(form, L"graphPanel");
            Click(form, L"buttonSolve");
            Check(Find(form, L"buttonSolve")->Visible && degree->Enabled, "calculation locked controls");
            Field(form, L"textBoxQuadraticC")->Text = L"-4";
            Check(Find(form, L"labelCalculationStatus")->Text->Contains(L"пересчитайте"), "changed coefficients missing status");
            Field(form, L"textBoxQuadraticB")->Text = L"abc";
            Check(Field(form, L"textBoxQuadraticB")->BackColor == Color::MistyRose, "letters not highlighted");
            Click(form, L"buttonSolve");
            Check(Find(form, L"labelInputError")->Text->Contains(L"Введите число"), "missing inline error for letters");
            Field(form, L"textBoxQuadraticB")->Text = L"0";
            Check(Field(form, L"textBoxQuadraticB")->BackColor == Color::White, "correction did not clear highlight");
            double scale;
            Check(Find(form, L"buttonZoomIn") == nullptr && Find(form, L"buttonZoomOut") == nullptr &&
                  Find(form, L"buttonGraph") == nullptr, "mouse-only zoom still has toolbar buttons");
            Click(form, L"buttonGraphSettings");
            Check(Find(form, L"graphSettings")->Visible, "graph settings did not expand");
            auto graphLeft = Field(form, L"textBoxGraphLeft");
            auto graphRight = Field(form, L"textBoxGraphRight");
            auto graphBottom = Field(form, L"textBoxGraphBottom");
            auto graphTop = Field(form, L"textBoxGraphTop");
            Check(graphLeft->Top == graphRight->Top && graphBottom->Top == graphTop->Top &&
                  graphLeft->Left == graphBottom->Left && graphRight->Left == graphTop->Left,
                  "graph range fields do not align in rows and columns");
            Field(form, L"textBoxGraphLeft")->Text = L"-2";
            Field(form, L"textBoxGraphRight")->Text = L"2";
            Click(form, L"buttonApplyGraph");
            Check(Math::Abs(safe_cast<double>(GraphValue(graph, L"scaleX_")) - graph->Width / 4.0) < 1e-10,
                  "manual x range not applied");
            safe_cast<CheckBox^>(Find(form, L"checkBoxAutoY"))->Checked = false;
            Check(Field(form, L"textBoxGraphBottom")->Enabled && Field(form, L"textBoxGraphTop")->Enabled,
                  "manual y fields disabled");
            Field(form, L"textBoxGraphBottom")->Text = L"-10";
            Field(form, L"textBoxGraphTop")->Text = L"10";
            Click(form, L"buttonApplyGraph");
            Check(Math::Abs(safe_cast<double>(GraphValue(graph, L"scaleY_")) - graph->Height / 20.0) < 1e-10,
                  "manual y range not applied");
            scale = safe_cast<double>(GraphValue(graph, L"scaleX_"));
            Field(form, L"textBoxGraphRight")->Text = L"-3";
            Click(form, L"buttonApplyGraph");
            Check(safe_cast<double>(GraphValue(graph, L"scaleX_")) == scale, "invalid range changed graph");
            Check(Find(form, L"labelCoordinates")->Text->Contains(L"меньше"), "range error not visible");
            Field(form, L"textBoxGraphRight")->Text = L"abc";
            Click(form, L"buttonApplyGraph");
            Check(Field(form, L"textBoxGraphRight")->BackColor == Color::MistyRose, "invalid graph field not highlighted");
            Field(form, L"textBoxGraphRight")->Text = L"2";
            safe_cast<CheckBox^>(Find(form, L"checkBoxAutoY"))->Checked = true;
            Click(form, L"buttonApplyGraph");
            double oldScaleY = safe_cast<double>(GraphValue(graph, L"scaleY_"));
            Field(form, L"textBoxQuadraticA")->Text = L"100";
            Check(safe_cast<double>(GraphValue(graph, L"scaleY_")) < oldScaleY, "automatic y not updated with coefficients");
            GraphEvent(graph, L"OnMouseMove", gcnew MouseEventArgs(MouseButtons::None, 0, 100, 100, 0));
            Check(Find(form, L"labelCoordinates")->Text->Contains(L"x ="), "hover coordinates missing");
            PaintGraph(graph);
            for each (Drawing::Size size in gcnew cli::array<Drawing::Size>{Drawing::Size(800, 680), Drawing::Size(1066, 759)})
            {
                form->Size = size;
                Application::DoEvents();
                auto toolbarButton = Find(form, L"buttonGraphSettings");
                Check(toolbarButton->Right <= toolbarButton->Parent->ClientSize.Width, "graph settings button clipped");
                auto apply = Find(form, L"buttonApplyGraph");
                Check(apply->Right <= apply->Parent->ClientSize.Width &&
                      apply->Bottom <= apply->Parent->ClientSize.Height, "apply range button clipped");
                auto autoY = Find(form, L"checkBoxAutoY");
                Check(autoY->Right <= autoY->Parent->ClientSize.Width, "automatic Y option clipped");
            }
            String^ directory = IO::Path::Combine(AppDomain::CurrentDomain->BaseDirectory, L"previews");
            IO::Directory::CreateDirectory(directory);
            degree->SelectedIndex = 2;
            method->SelectedIndex = 1;
            SetCoefficients(form, L"Cube", gcnew cli::array<String^>{L"1", L"-6", L"11", L"-6"});
            EditSettings(form, L"0", L"4", L"1e-9", false);
            Click(form, L"buttonSolve");
            Bitmap^ bitmap = gcnew Bitmap(form->Width, form->Height);
            form->DrawToBitmap(bitmap, Rectangle(0, 0, bitmap->Width, bitmap->Height));
            bitmap->Save(IO::Path::Combine(directory, L"friendly.png"));
            delete bitmap;
            Check(Application::OpenForms->Count == 1, "settings opened another window");
        }
        finally
        {
            form->Close();
            delete form;
        }
    }

    void UIFlow()
    {
        Project1::MyForm^ form = gcnew Project1::MyForm();
        try
        {
            form->Show();
            Application::DoEvents();
            auto degree = Choice(form, L"comboBoxDegree");
            auto method = Choice(form, L"comboBoxMethod");
            auto result = safe_cast<RichTextBox^>(Find(form, L"richTextBoxHistory"));
            Check(Find(form, L"buttonSearchSettings")->Visible, "search dialog button hidden");
            Check(GraphValue(Find(form, L"graphPanel"), L"coefficients_") == nullptr, "graph enabled with empty coefficients");
            SetCoefficients(form, L"Linear", gcnew cli::array<String^>{L"2", L"-4"});
            Control^ graph = Find(form, L"graphPanel");
            Check(graph != nullptr && graph->FindForm() == form, "graph not embedded in main form");
            Check(GraphValue(Find(form, L"graphPanel"), L"coefficients_") != nullptr, "live graph unavailable before solving");
            auto flags = Reflection::BindingFlags::Instance | Reflection::BindingFlags::NonPublic;
            auto coefficientData = graph->GetType()->GetField(L"coefficients_", flags);
            auto rootData = graph->GetType()->GetField(L"realRoots_", flags);
            auto scaleData = graph->GetType()->GetField(L"scaleY_", flags);
            double scale = safe_cast<double>(scaleData->GetValue(graph));
            Field(form, L"textBoxLinearA")->Text = L"3,5";
            Check(safe_cast<cli::array<double>^>(coefficientData->GetValue(graph))[0] == 3.5,
                  "coefficient edit not reflected in graph");
            Check(safe_cast<double>(scaleData->GetValue(graph)) == scale, "live edit changed scale");
            Field(form, L"textBoxLinearA")->Text = L"-";
            Check(coefficientData->GetValue(graph) == nullptr, "invalid input left stale graph");
            Field(form, L"textBoxLinearA")->Text = L"2";
            Click(form, L"buttonSolve");
            Check(result->Text->Contains(L"x1 = 2"), "linear result missing");
            Check(result->Text->Contains(L"P(x1) = (2)·(2) + (-4) ≈ 0"), "linear substitution missing");
            Check(!Field(form, L"textBoxLinearA")->ReadOnly, "coefficients cannot be edited after solving");
            Check(Application::OpenForms[L"GraphForm"] == nullptr, "graph opened automatically");
            Check(Application::OpenForms[L"GraphForm"] == nullptr, "scale button opened separate graph");
            Check(safe_cast<cli::array<double>^>(rootData->GetValue(graph))->Length == 1,
                  "solved root not marked");
            Field(form, L"textBoxLinearB")->Text = L"-6";
            Check(degree->Enabled && Find(form, L"buttonSolve")->Visible, "edit did not allow recalculation");
            Check(safe_cast<cli::array<double>^>(rootData->GetValue(graph))->Length == 0,
                  "edit left stale root marker");
            Click(form, L"buttonSolve");
            Check(result->Text->Contains(L"x1 = 3"), "edited equation not recalculated");
            int oldLength = result->TextLength;
            Click(form, L"buttonReset");
            Check(result->TextLength == oldLength, "reset erased history");
            degree->SelectedIndex = 2;
            method->SelectedIndex = 1;
            SetCoefficients(form, L"Cube", gcnew cli::array<String^>{L"1", L"-6", L"11", L"-6"});
            Click(form, L"buttonSolve");
            Check(result->Text->Contains(L"введите обе границы") && degree->Enabled,
                  "numerical solve accepted missing interval");
            EditSettings(form, L"-1", L"1", L"1e-9", true);
            int beforeMissing = result->TextLength;
            Click(form, L"buttonSolve");
            Check(result->Text->Substring(beforeMissing)->Contains(L"введите обе границы"),
                  "cancelled first settings allowed numerical solve");
            auto defaults = EditSettings(form, L"0", L"4", L"1e-9", false);
            Check(defaults->initialLeft == L"", "interval not initially empty");
            Check(defaults->initialAccuracy->Replace(L',', L'.') == L"0.000001", "accuracy format");
            auto cancelled = EditSettings(form, L"20", L"30", L"0,5", true);
            Check(cancelled->initialLeft == L"0", "settings not loaded");
            auto reopened = EditSettings(form, L"20", L"30", L"0.5", true);
            Check(reopened->initialLeft == L"0", "cancel changed settings");
            Click(form, L"buttonSolve");
            Check(result->Text->Contains(L"x3"), "multiple roots missing");
            Check(result->Text->Contains(L"x1 = 2"), "old result disappeared");
            result->Select(0, 1);
            Check(result->SelectionColor == Color::DimGray, "old result not dimmed");
            result->Select(result->TextLength - 3, 1);
            Check(result->SelectionBackColor == Color::LightYellow, "latest result not highlighted");
            Click(form, L"buttonReset");
            EditSettings(form, L"1,5", L"2,5", L"1e-9", false, false);
            oldLength = result->TextLength;
            Click(form, L"buttonSolve");
            String^ last = result->Text->Substring(oldLength);
            Check(last->Contains(L"один корень") && !last->Contains(L"x2 ="), "single mode returned several roots");
            Click(form, L"buttonReset");
            oldLength = result->TextLength;
            Click(form, L"buttonCompare");
            last = result->Text->Substring(oldLength);
            Check(last->Contains(L"Аналитический метод") && last->Contains(L"Численный метод"),
                  "comparison missing one method");
            Check(last->Contains(L"x3"), "analytical comparison roots missing");
            Check(last->IndexOf(L"P(x1)") < last->LastIndexOf(L"P(x1)"), "comparison missing substitution for one method");
            Click(form, L"buttonReset");
            EditSettings(form, L"0", L"4", L"0.000000000001", false);
            auto minimum = EditSettings(form, L"0", L"4", L"1e-9", false);
            Check(minimum->initialAccuracy->Replace(L',', L'.') == L"0.000000000001", "minimum accuracy rounded");
            degree->SelectedIndex = 4;
            Check(!Find(form, L"buttonCompare")->Visible, "quintic comparison available");
            SetCoefficients(form, L"Fifth", gcnew cli::array<String^>{L"1", L"0", L"-5", L"0", L"4", L"0"});
            EditSettings(form, L"-3", L"3", L"1e-9", false);
            oldLength = result->TextLength;
            Click(form, L"buttonSolve");
            Check(result->Text->Substring(oldLength)->Contains(L"x5"), "quintic roots missing");
            Check(result->Text->Substring(oldLength)->Contains(L"P(x5)"), "quintic substitution missing");
            Click(form, L"buttonClearHistory");
            Check(result->TextLength == 0, "history was not cleared");
            Check(Field(form, L"textBoxFifthA")->Text == L"1" &&
                  safe_cast<cli::array<double>^>(rootData->GetValue(graph))->Length == 5,
                  "clearing history changed coefficients or graph");
            Click(form, L"buttonSolve");
            Check(result->Text->StartsWith(L"Расчёт №1") && result->Text->Contains(L"P(x5)"),
                  "solving after clearing did not start a new history");
            String^ directory = IO::Path::Combine(AppDomain::CurrentDomain->BaseDirectory, L"previews");
            IO::Directory::CreateDirectory(directory);
            Bitmap^ bitmap = gcnew Bitmap(form->Width, form->Height);
            form->DrawToBitmap(bitmap, Rectangle(0, 0, bitmap->Width, bitmap->Height));
            bitmap->Save(IO::Path::Combine(directory, L"history.png"));
            delete bitmap;
            bitmap = gcnew Bitmap(graph->Width, graph->Height);
            graph->DrawToBitmap(bitmap, Rectangle(0, 0, bitmap->Width, bitmap->Height));
            bitmap->Save(IO::Path::Combine(directory, L"graph.png"));
            delete bitmap;

            degree->SelectedIndex = 1;
            EditSettings(form, L"0", L"0,2", L"1e-9", false);
            SetCoefficients(form, L"Quadratic", gcnew cli::array<String^>{L"1", L"-0,06", L"0,0008"});
            oldLength = result->TextLength;
            Click(form, L"buttonCompare");
            last = result->Text->Substring(oldLength);
            Check(last->Contains(L"знак меняется с + на −") && last->Contains(L"знак меняется с − на +"),
                  "comparison does not explain both close numerical roots");

            SetCoefficients(form, L"Quadratic", gcnew cli::array<String^>{L"1", L"-0,25", L"0,015625"});
            oldLength = result->TextLength;
            Click(form, L"buttonCompare");
            last = result->Text->Substring(oldLength);
            Check(last->Contains(L"В точке разбиения") && last->Contains(L"производная равна нулю и P(x) ≈ 0"),
                  "comparison does not explain the repeated root");
        }
        finally
        {
            form->Close();
            delete form;
        }
    }
}
[STAThread]
int main()
{
    Application::EnableVisualStyles();
    Test("Horner real and complex",
         []
         {
             Polynomial p({1, -5, 6});
             Check(p.Evaluate(2.0) == 0 && abs(p.Evaluate(Complex(0, 1)) - Complex(5, -5)) < 1e-12, "Horner");
         });
    Test("linear root",
         []
         {
             Roots(LinearEquation(), {2, -4}, {2});
         });
    Test("linear no solutions",
         []
         {
             Check(LinearEquation().Solve(Polynomial({0, 1})).kind == SolutionKind::None, "kind");
         });
    Test("linear infinite solutions",
         []
         {
             Check(LinearEquation().Solve(Polynomial({0, 0})).kind == SolutionKind::Infinite, "kind");
         });
    Test("quadratic two real",
         []
         {
             Roots(QuadraticEquation(), {1, -5, 6}, {2, 3});
         });
    Test("quadratic repeated",
         []
         {
             Roots(QuadraticEquation(), {1, -2, 1}, {1, 1});
         });
    Test("quadratic complex",
         []
         {
             Roots(QuadraticEquation(), {1, 0, 1}, {Complex(0, 1), Complex(0, -1)});
         });
    Test("quadratic zero root",
         []
         {
             Roots(QuadraticEquation(), {1, -2, 0}, {0, 2});
         });
    Test("quadratic cancellation",
         []
         {
             Roots(QuadraticEquation(), {1, -1e8, 1}, {1e8, 1e-8});
         });
    Test("quadratic coefficient scale",
         []
         {
             Roots(QuadraticEquation(), {1e200, -5e200, 6e200}, {2, 3});
         });
    Test("Cardano three real",
         []
         {
             Roots(CubeEquation(), {1, -6, 11, -6}, {1, 2, 3});
         });
    Test("Cardano complex pair",
         []
         {
             Roots(CubeEquation(),
                   {1, 0, 0, -1},
                   {1, Complex(-0.5, sqrt(3.0) / 2), Complex(-0.5, -sqrt(3.0) / 2)});
         });
    Test("Cardano triple root",
         []
         {
             Roots(CubeEquation(), {1, -3, 3, -1}, {1, 1, 1});
         });
    Test("Cardano double root",
         []
         {
             Roots(CubeEquation(), {1, 0, -3, 2}, {-2, 1, 1});
         });
    Test("Cardano zero roots",
         []
         {
             Roots(CubeEquation(), {1, 0, -1, 0}, {-1, 0, 1});
             Roots(CubeEquation(), {1, 0, 0, 0}, {0, 0, 0});
         });
    Test("Ferrari four real",
         []
         {
             Roots(QuarticEquation(), {1, -10, 35, -50, 24}, {1, 2, 3, 4});
         });
    Test("Ferrari nonzero q",
         []
         {
             Roots(QuarticEquation(), {1, -7, 5, 31, -30}, {-2, 1, 3, 5});
         });
    Test("Ferrari complex biquadratic",
         []
         {
             Roots(QuarticEquation(),
                   {1, 0, 5, 0, 4},
                   {Complex(0, 1), Complex(0, -1), Complex(0, 2), Complex(0, -2)});
         });
    Test("Ferrari quadruple root",
         []
         {
             Roots(QuarticEquation(), {1, -4, 6, -4, 1}, {1, 1, 1, 1});
         });
    Test("Ferrari mixed roots",
         []
         {
             Roots(QuarticEquation(), {1, -1, -1, -1, -2}, {-1, 2, Complex(0, 1), Complex(0, -1)});
         });
    Test("Ferrari zero polynomial powers",
         []
         {
             Roots(QuarticEquation(), {1, 0, 0, 0, 0}, {0, 0, 0, 0});
         });
    Test("bisection all cubic roots",
         []
         {
             Roots(BisectionSolver(Settings(0, 4)), {1, -6, 11, -6}, {1, 2, 3});
         });
    Test("bisection fifth five roots",
         []
         {
             Roots(BisectionSolver(Settings(-3, 3)), {1, 0, -5, 0, 4, 0}, {-2, -1, 0, 1, 2});
         });
    Test("bisection same signs at full bounds",
         []
         {
             Roots(BisectionSolver(Settings(-3, 3)), {1, 0, -4}, {-2, 2});
         });
    Test("bisection endpoint and duplicate node",
         []
         {
             Roots(BisectionSolver(Settings(-1, 1)), {1, 0, -1, 0}, {-1, 0, 1});
         });
    Test("bisection root near the right boundary",
         []
         {
             Roots(BisectionSolver(Settings(0, 1)), {1, -0.95}, {0.95});
         });
    Test("bisection no real roots",
         []
         {
             Check(BisectionSolver(Settings(-2, 2)).Solve(Polynomial({1, 0, 1})).kind ==
                       SolutionKind::None,
                   "kind");
         });
    Test("bisection finds repeated roots between former scan points", []
    {
        Roots(BisectionSolver(Settings(0, 0.2)), {1, -0.25, 0.015625}, {0.125});
        Roots(BisectionSolver(Settings(0, 0.2)), {1, -0.375, 0.046875, -0.001953125}, {0.125});
        Roots(BisectionSolver(Settings(0, 0.6)), {1, -0.6, 0.09}, {0.3});
        Roots(BisectionSolver(Settings(-1, 2)), {1, -0.25, -0.734375, -0.0625, 0.05078125, -0.00390625},
              {-0.5, 0.125, 1});
    });
    Test("a stationary point slightly above zero is not a root", []
    {
        Roots(BisectionSolver(Settings(0, 0.2, 1e-4)), {1, -0.25, 0.015625000001}, {});
    });
    Test("bisection accuracy in x",
         []
         {
             const double root =
                 BisectionSolver(Settings(1, 2, 1e-7)).Solve(Polynomial({1, 0, -2})).roots[0].real();
             Check(abs(root - sqrt(2.0)) <= 1e-7, "accuracy");
         });
    Test("invalid coefficients",
         []
         {
             Reject(
                 []
                 {
                     Polynomial p({0, 1, 2});
                 });
             Reject(
                 []
                 {
                     Polynomial p({1, numeric_limits<double>::infinity()});
                 });
             Reject(
                 []
                 {
                     Polynomial p({1, numeric_limits<double>::quiet_NaN()});
                 });
             Reject(
                 []
                 {
                     Polynomial p({1});
                 });
         });
    Test("invalid numerical settings",
         []
         {
             Reject(
                 []
                 {
                     BisectionSolver s(Settings(1, 1));
                 });
             Reject(
                 []
                 {
                     BisectionSolver s(Settings(2, 1));
                 });
             Reject(
                 []
                 {
                     BisectionSolver s(Settings(0, 1, 0));
                 });
             Reject(
                 []
                 {
                     BisectionSolver s(Settings(0, 1, -1));
                 });
             Reject(
                 []
                 {
                     BisectionSolver s(Settings(0, numeric_limits<double>::infinity()));
                 });
         });
    Test("overflow is reported",
         []
         {
             Reject(
                 []
                 {
                     BisectionSolver(Settings(1e100, 2e100)).Solve(Polynomial({1e300, 1, 1}));
                 });
         });
    Test("wrong solver degree",
         []
         {
             Reject(
                 []
                 {
                     LinearEquation().Solve(Polynomial({1, 2, 3}));
                 });
         });
    Test("substitution detects invalid root",
         []
         {
             Polynomial p({1, 0, -1});
             Solution s;
             s.roots = {2};
             VerifySolution(p, s);
             Check(!s.verified, "false verification");
         });
    Test("generated quartics preserve all roots",
         []
         {
             mt19937 engine(42);
             uniform_int_distribution<int> pick(-5, 5);
             for (int test = 0; test < 100; ++test)
             {
                 vector<double> c{1};
                 vector<Complex> roots;
                 for (int i = 0; i < 4; ++i)
                 {
                     double root = pick(engine);
                     roots.emplace_back(root);
                     vector<double> next(c.size() + 1, 0);
                     for (size_t j = 0; j < c.size(); ++j)
                     {
                         next[j] += c[j];
                         next[j + 1] -= root * c[j];
                     }
                     c = next;
                 }
                 Roots(QuarticEquation(), c, roots, 1e-4);
             }
         });
    Test("generated Cardano roots",
         []
         {
             mt19937 engine(109);
             uniform_real_distribution<double> pick(-5, 5);
             for (int test = 0; test < 100; ++test)
             {
                 double real = pick(engine);
                 double a = pick(engine);
                 double b = 0.5 + abs(pick(engine));
                 Roots(CubeEquation(),
                       {1, -2 * a - real, a * a + b * b + 2 * a * real, -real * (a * a + b * b)},
                       {real, Complex(a, b), Complex(a, -b)},
                       1e-6);
             }
         });
    Test("generated Ferrari complex pairs",
         []
         {
             mt19937 engine(110);
             uniform_real_distribution<double> pick(-5, 5);
             for (int test = 0; test < 100; ++test)
             {
                 double a = pick(engine);
                 double b = 0.5 + abs(pick(engine));
                 double c = pick(engine);
                 double d = 0.5 + abs(pick(engine));
                 const double first = a * a + b * b;
                 const double second = c * c + d * d;
                 Roots(QuarticEquation(),
                       {1,
                        -2 * (a + c),
                        first + second + 4 * a * c,
                        -2 * (a * second + c * first),
                        first * second},
                       {Complex(a, b), Complex(a, -b), Complex(c, d), Complex(c, -d)},
                       1e-6);
             }
         });
    Test("bisection insufficient precision is reported",
         []
         {
             Reject(
                 []
                 {
                     BisectionSolver(Settings(1, 2, 1e-30)).Solve(Polynomial({1, 0, -2}));
                 });
         });
    Test("bisection coarse accuracy warns on substitution",
         []
         {
             Polynomial polynomial({1, -0.1});
             Solution result = BisectionSolver(Settings(0, 2, 1)).Solve(polynomial);
             VerifySolution(polynomial, result);
             Check(!result.verified && result.roots.size() == 1, "coarse root did not warn");
         });
    Test("nonfinite settings rejected",
         []
         {
             Reject(
                 []
                 {
                     BisectionSolver s(Settings(0, 1, numeric_limits<double>::infinity()));
                 });
             Reject(
                 []
                 {
                     BisectionSolver s(Settings(numeric_limits<double>::quiet_NaN(), 1));
                 });
             Reject(
                 []
                 {
                     BisectionSolver s(Settings(0, 1, numeric_limits<double>::infinity()));
                 });
         });
    Test("verification rejects nonfinite roots",
         []
         {
             Reject(
                 []
                 {
                     Polynomial polynomial({1, -1});
                     Solution result;
                     result.roots.push_back(numeric_limits<double>::infinity());
                     VerifySolution(polynomial, result);
                 });

             Reject(
                 []
                 {
                     Polynomial polynomial({1, -1});
                     Solution result;
                     result.roots.push_back(numeric_limits<double>::quiet_NaN());
                     VerifySolution(polynomial, result);
                 });
         });
    Test("headers included in two translation units",
         []
         {
             Check(HeaderCompileCheck() == 1, "header linkage failed");
         });
    Test("single bisection without scan", []
    {
        SearchSettings settings = Settings(1, 2);
        settings.findAll = false;
        Roots(BisectionSolver(settings), {1, 0, -2}, {sqrt(2.0)});
    });
    Test("single bisection endpoint", []
    {
        SearchSettings settings = Settings(1, 3);
        settings.findAll = false;
        Roots(BisectionSolver(settings), {1, -1}, {1});
    });
    Test("single mode finds the first root even when endpoint signs match", []
    {
        SearchSettings settings = Settings(-2, 2);
        settings.findAll = false;
        Roots(BisectionSolver(settings), {1, 0, -1}, {-1});
        Roots(BisectionSolver(settings), {1, -0.25, 0.015625}, {0.125});
    });
    Test("single bisection returns one of several roots", []
    {
        SearchSettings settings = Settings(0, 4);
        settings.findAll = false;
        Solution result = BisectionSolver(settings).Solve(Polynomial({1, -6, 11, -6}));
        Check(result.roots.size() == 1, "single mode returned several roots");
    });
    Test("empty bounds rejected", []
    {
        Reject([]
        {
            SearchSettings settings;
            BisectionSolver solver(settings);
        });
    });
    Test("empty interval field rejected",
         []
         {
             Project1::SearchSettingsForm^ dialog = gcnew Project1::SearchSettingsForm();
             try
             {
                 auto flags = System::Reflection::BindingFlags::Instance |
                              System::Reflection::BindingFlags::NonPublic;
                 auto method = dialog->GetType()->GetMethod(L"ReadNumber", flags);
                 bool rejected = false;
                 try
                 {
                     method->Invoke(dialog, gcnew cli::array<Object^>{Field(dialog, L"textBoxLeft"), L"Левая граница"});
                 }
                 catch (System::Reflection::TargetInvocationException^ error)
                 {
                     rejected = dynamic_cast<ArgumentException^>(error->InnerException) != nullptr;
                 }
                 Check(rejected, "blank bound accepted");
             }
             finally
             {
                 delete dialog;
             }
         });
    Test("live input matrix: all degrees, fields, invalid text and window sizes", LiveInputMatrix);
    Test("analytical roots with very small and large coefficient scales", []
    {
        for (double scale : {1e-250, 1e-100, 1.0, 1e100, 1e250})
        {
            Roots(QuadraticEquation(), {scale, -5 * scale, 6 * scale}, {2, 3});
            Roots(CubeEquation(), {scale, -6 * scale, 11 * scale, -6 * scale}, {1, 2, 3});
            Roots(QuarticEquation(), {scale, -10 * scale, 35 * scale, -50 * scale, 24 * scale}, {1, 2, 3, 4});
        }
    });
    Test("400 generated numerical equations of degrees two through five", []
    {
        mt19937 engine(1203);
        uniform_real_distribution<double> jitter(-0.1, 0.1);
        for (int degree = 2; degree <= 5; ++degree)
        {
            for (int test = 0; test < 100; ++test)
            {
                vector<double> coefficients{1};
                vector<Complex> expected;
                for (int i = 0; i < degree; ++i)
                {
                    double root = -2 + i * 1.1 + jitter(engine);
                    expected.push_back(root);
                    vector<double> next(coefficients.size() + 1, 0);
                    for (size_t j = 0; j < coefficients.size(); ++j)
                    {
                        next[j] += coefficients[j];
                        next[j + 1] -= root * coefficients[j];
                    }
                    coefficients = next;
                }
                Roots(BisectionSolver(Settings(-3, 4)), coefficients, expected);
            }
        }
    });
    Test("analytical and numerical roots agree with known roots", []
    {
        const vector<double> linear{1, 2};
        const vector<double> quadratic{1, 1.7, -0.6};
        const vector<double> cubic{1, 0.2, -3.15, 0.9};
        const vector<double> quartic{1, -2.1, -3.61, 8.145, -2.07};
        const vector<double> quintic{1, -0.7, -6.55, 3.091, 9.333, -2.898};
        const BisectionSolver allRoots(Settings(-3.03, 3.07, 1e-10));

        Roots(LinearEquation(), linear, {-2});
        Roots(allRoots, linear, {-2});
        Roots(QuadraticEquation(), quadratic, {-2, 0.3});
        Roots(allRoots, quadratic, {-2, 0.3});
        Roots(CubeEquation(), cubic, {-2, 0.3, 1.5});
        Roots(allRoots, cubic, {-2, 0.3, 1.5});
        Roots(QuarticEquation(), quartic, {-2, 0.3, 1.5, 2.3});
        Roots(allRoots, quartic, {-2, 0.3, 1.5, 2.3});
        Roots(allRoots, quintic, {-2, -1.4, 0.3, 1.5, 2.3});

        SearchSettings singleRoot = Settings(0.1, 0.6, 1e-10);
        singleRoot.findAll = false;
        Roots(BisectionSolver(singleRoot), quintic, {0.3}, singleRoot.accuracy);
    });
    Test("bisection finds both close roots", []
    {
        Roots(BisectionSolver(Settings(0, 0.2, 1e-12)), {1, -0.06, 0.0008}, {0.02, 0.04}, 1e-11);
        Roots(BisectionSolver(Settings(0.9, 1.1, 1e-10)), {1, -2, 0.999999999999}, {0.999999, 1.000001}, 1e-9);
    });
    Test("bisection handles a wide interval", []
    {
        Roots(BisectionSolver(Settings(0, 1000000)), {1, -500000}, {500000});
    });
    Test("graph zoom, pan, reset, empty and deferred resize", GraphInteraction);
    Test("extreme finite root graph coordinates", ExtremeGraph);
    Test("UI locales, errors, complex roots and 1000 live edit cycles", UIValidationAndStress);
    Test("method selection, modal root settings and mouse-only graph", FriendlyControls);
    Test("form methods, results, reset, input and layouts", UIFlow);
    cout << passed << " passed, " << failed << " failed\n";
    if (failed == 0)
    {
        return 0;
    }

    return 1;
}
