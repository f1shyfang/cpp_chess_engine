using System;
using System.Drawing;
using System.Windows.Forms;
using System.IO;

namespace ChessGUI
{
    public partial class MainForm : Form
    {
        private UCIEngine _engine;
        private ChessPosition _position;
        private ChessboardControl _chessboard;
        private Label _statusLabel;
        private Label _moveHistoryLabel;
        private TextBox _moveHistoryText;
        private Button _newGameButton;
        private Button _undoButton;
        private ComboBox _difficultyCombo;
        private bool _playerIsWhite = true;
        private bool _engineThinking = false;

        public MainForm()
        {
            InitializeComponent();
            InitializeUI();
            InitializeEngine();
        }

        private void InitializeUI()
        {
            Text = "Chess Engine GUI";
            Size = new Size(900, 700);
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = Color.LightGray;

            // Left panel - Chessboard
            Panel leftPanel = new Panel
            {
                Size = new Size(500, 500),
                Location = new Point(10, 10),
                BackColor = Color.White,
                BorderStyle = BorderStyle.FixedSingle
            };

            _chessboard = new ChessboardControl();
            _chessboard.Location = new Point(0, 0);
            _chessboard.MoveMade += Chessboard_MoveMade;
            leftPanel.Controls.Add(_chessboard);

            // Right panel - Controls
            Panel rightPanel = new Panel
            {
                Size = new Size(350, 500),
                Location = new Point(530, 10),
                BackColor = Color.WhiteSmoke
            };

            // Difficulty selector
            Label diffLabel = new Label { Text = "Difficulty:", Location = new Point(10, 10), AutoSize = true };
            _difficultyCombo = new ComboBox
            {
                Location = new Point(10, 30),
                Width = 150,
                DropDownStyle = ComboBoxStyle.DropDownList
            };
            _difficultyCombo.Items.AddRange(new string[] { "Easy (5 plies)", "Medium (10 plies)", "Hard (15 plies)", "Expert (20 plies)" });
            _difficultyCombo.SelectedIndex = 1;

            // Status label
            _statusLabel = new Label
            {
                Text = "Ready. You are White.",
                Location = new Point(10, 70),
                Width = 330,
                Height = 40,
                AutoSize = false,
                BorderStyle = BorderStyle.FixedSingle,
                Padding = new Padding(5)
            };

            // New Game button
            _newGameButton = new Button
            {
                Text = "New Game",
                Location = new Point(10, 120),
                Width = 100,
                Height = 35
            };
            _newGameButton.Click += NewGameButton_Click;

            // Undo button
            _undoButton = new Button
            {
                Text = "Undo",
                Location = new Point(120, 120),
                Width = 100,
                Height = 35,
                Enabled = false
            };
            _undoButton.Click += UndoButton_Click;

            // Move history
            _moveHistoryLabel = new Label
            {
                Text = "Move History:",
                Location = new Point(10, 165),
                AutoSize = true
            };

            _moveHistoryText = new TextBox
            {
                Location = new Point(10, 185),
                Size = new Size(310, 290),
                Multiline = true,
                ReadOnly = true,
                ScrollBars = ScrollBars.Vertical
            };

            rightPanel.Controls.Add(diffLabel);
            rightPanel.Controls.Add(_difficultyCombo);
            rightPanel.Controls.Add(_statusLabel);
            rightPanel.Controls.Add(_newGameButton);
            rightPanel.Controls.Add(_undoButton);
            rightPanel.Controls.Add(_moveHistoryLabel);
            rightPanel.Controls.Add(_moveHistoryText);

            Controls.Add(leftPanel);
            Controls.Add(rightPanel);
        }

        private void InitializeEngine()
        {
            _position = new ChessPosition();
            _chessboard.SetPosition(_position.FEN);

            string enginePath = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "chess_engine.exe");
            
            if (!File.Exists(enginePath))
            {
                // Try to find it in common locations
                enginePath = Path.Combine(Directory.GetParent(AppDomain.CurrentDomain.BaseDirectory).FullName, "chess_engine.exe");
            }

            if (!File.Exists(enginePath))
            {
                _statusLabel.Text = "ERROR: chess_engine.exe not found!";
                _statusLabel.ForeColor = Color.Red;
                return;
            }

            _engine = new UCIEngine(enginePath);
            _engine.BestMoveReceived += Engine_BestMoveReceived;

            if (!_engine.Start())
            {
                _statusLabel.Text = "ERROR: Failed to start engine!";
                _statusLabel.ForeColor = Color.Red;
            }
            else
            {
                _statusLabel.Text = "Engine started. Ready!";
                _statusLabel.ForeColor = Color.Green;
            }
        }

        private void Chessboard_MoveMade(object sender, ChessMove move)
        {
            if (!_engine.IsInitialized)
            {
                MessageBox.Show("Engine is not ready!", "Engine Error", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }

            if (_engineThinking)
            {
                MessageBox.Show("Engine is thinking. Please wait.", "Engine Busy", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            string moveUCI = move.ToUCI();
            _position.AddMove(moveUCI);
            _moveHistoryText.AppendText(moveUCI + " ");

            _statusLabel.Text = "Your move: " + moveUCI;
            _statusLabel.ForeColor = Color.Blue;

            _engineThinking = true;
            _statusLabel.Text = "Engine is thinking...";
            _statusLabel.ForeColor = Color.Orange;

            int depth = GetDifficultyDepth();
            _engine.GetBestMove(_position.FEN, depth);

            _undoButton.Enabled = true;
        }

        private void Engine_BestMoveReceived(object sender, string response)
        {
            Invoke(new Action(() =>
            {
                _engineThinking = false;
                
                // Parse bestmove response: "bestmove e2e4 ponder e7e5"
                string[] parts = response.Split(' ');
                if (parts.Length > 1 && parts[0] == "bestmove")
                {
                    string bestMove = parts[1];
                    _position.AddMove(bestMove);
                    _moveHistoryText.AppendText(bestMove + " ");
                    _chessboard.SetPosition(_position.FEN);

                    _statusLabel.Text = "Engine move: " + bestMove;
                    _statusLabel.ForeColor = Color.Green;
                }
                else
                {
                    _statusLabel.Text = "Engine error or no move found";
                    _statusLabel.ForeColor = Color.Red;
                }
            }));
        }

        private void NewGameButton_Click(object sender, EventArgs e)
        {
            _position.Reset();
            _chessboard.SetPosition(_position.FEN);
            _moveHistoryText.Clear();
            _statusLabel.Text = "New game started. You are White.";
            _statusLabel.ForeColor = Color.Blue;
            _undoButton.Enabled = false;
        }

        private void UndoButton_Click(object sender, EventArgs e)
        {
            MessageBox.Show("Undo feature not yet implemented.", "Not Implemented", MessageBoxButtons.OK, MessageBoxIcon.Information);
        }

        private int GetDifficultyDepth()
        {
            return _difficultyCombo.SelectedIndex switch
            {
                0 => 5,   // Easy
                1 => 10,  // Medium
                2 => 15,  // Hard
                3 => 20,  // Expert
                _ => 10
            };
        }

        protected override void OnFormClosed(FormClosedEventArgs e)
        {
            _engine?.Stop();
            base.OnFormClosed(e);
        }
    }

    partial class MainForm
    {
        private void InitializeComponent()
        {
            // Designer would generate this, but we'll keep it minimal
        }
    }
}
